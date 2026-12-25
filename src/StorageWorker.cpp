#include "StorageWorker.h"

#include "Constants.h"
#include "Localization.h"
#include "resource.h"

#include <algorithm>
#include <chrono>
#include <utility>
#include <stdexcept>

namespace {
constexpr std::size_t kSnapshotBudget = 32 * 1024 * 1024;
constexpr std::size_t kLargePayloadBytes = 4 * 1024 * 1024;

bool HasLargePayload(const ClipboardItem &item) {
    std::size_t bytes = 0;
    for (const auto &format : item.data) {
        bytes += format.bytes.size();
        if (bytes >= kLargePayloadBytes) {
            return true;
        }
    }
    return false;
}
}

StorageWorker::StorageWorker(std::filesystem::path path)
    : m_path(std::move(path)) {}

StorageWorker::~StorageWorker() {
    Stop();
}

void StorageWorker::Start() {
    std::lock_guard lock(m_jobMutex);
    if (m_started) {
        return;
    }

    std::promise<void> ready;
    auto future = ready.get_future();
    m_stopping = false;
    m_thread = std::jthread(
        [this, ready = std::move(ready)](std::stop_token stop_token) mutable {
            ThreadMain(stop_token, std::move(ready));
        }
    );
    future.get();
    m_started = true;
}

void StorageWorker::Stop() {
    {
        std::lock_guard lock(m_jobMutex);
        if (!m_started && !m_thread.joinable()) {
            return;
        }
        m_stopping = true;
        m_searchStop.request_stop();
    }
    SetUiWindow(nullptr);
    m_thread.request_stop();
    m_jobCondition.notify_all();
    m_snapshotCondition.notify_all();
    if (m_thread.joinable()) {
        m_thread.join();
    }
    {
        std::lock_guard lock(m_jobMutex);
        m_jobs.clear();
        m_snapshotBytes = 0;
        m_started = false;
    }
}

void StorageWorker::SetUiWindow(HWND window) noexcept {
    std::vector<std::function<void()>> discarded;
    {
        std::lock_guard lock(m_callbackMutex);
        if (window == m_uiWindow) {
            return;
        }
        m_uiWindow = window;
        ++m_uiWindowVersion;
        discarded.swap(m_uiCallbacks);
    }
}

void StorageWorker::DrainUiCallbacks() {
    std::vector<std::function<void()>> callbacks;
    std::uint64_t window_version;
    {
        std::lock_guard lock(m_callbackMutex);
        window_version = m_uiWindowVersion;
        callbacks.swap(m_uiCallbacks);
    }
    for (auto &callback : callbacks) {
        {
            std::lock_guard lock(m_callbackMutex);
            if (m_stopping || window_version != m_uiWindowVersion) {
                break;
            }
        }
        if (callback) {
            callback();
        }
    }
}

void StorageWorker::Enqueue(Job job, std::size_t snapshot_bytes,
                            std::optional<std::stop_source> search_stop) {
    {
        std::unique_lock lock(m_jobMutex);
        if (snapshot_bytes != 0 && m_started) {
            m_snapshotCondition.wait_for(lock, std::chrono::milliseconds(5), [&] {
                // A single oversized snapshot can proceed once previous captures finish.
                return m_stopping || m_snapshotBytes <=
                    kSnapshotBudget - (std::min)(snapshot_bytes, kSnapshotBudget);
            });
        }
        if (!m_started || m_stopping) {
            throw std::runtime_error("Storage worker is not available");
        }
        QueuedJob queued{std::move(job), snapshot_bytes, search_stop.has_value()};
        if (search_stop && !m_jobs.empty() && m_jobs.back().search) {
            m_jobs.back().run.swap(queued.run);
            job.swap(queued.run);
        } else {
            m_jobs.push_back(std::move(queued));
        }
        if (search_stop) {
            m_searchStop.request_stop();
            m_searchStop = std::move(*search_stop);
        }
        m_snapshotBytes += snapshot_bytes;
    }
    m_jobCondition.notify_one();
}

void StorageWorker::ThreadMain(std::stop_token stop_token, std::promise<void> ready) {
    try {
        Database database(m_path);
        ready.set_value();

        m_releaseWhenIdle = false;
        while (!stop_token.stop_requested()) {
            QueuedJob job;
            {
                std::unique_lock lock(m_jobMutex);
                const auto ready_to_run = [&] {
                    return stop_token.stop_requested() || !m_jobs.empty();
                };
                if (m_releaseWhenIdle) {
                    if (!m_jobCondition.wait_for(lock, std::chrono::seconds(3), ready_to_run)) {
                        m_releaseWhenIdle = false;
                        lock.unlock();
                        database.ReleaseMemory();
                        continue;
                    }
                } else {
                    m_jobCondition.wait(lock, ready_to_run);
                }
                if (stop_token.stop_requested()) {
                    break;
                }
                job = std::move(m_jobs.front());
                m_jobs.pop_front();
            }
            job.run(database, stop_token);
            if (job.snapshot_bytes != 0) {
                job.run = {}; // Destroy the capture before reporting its memory as available.
                {
                    std::lock_guard lock(m_jobMutex);
                    m_snapshotBytes -= job.snapshot_bytes;
                }
                m_snapshotCondition.notify_all();
                m_releaseWhenIdle |= job.snapshot_bytes >= kLargePayloadBytes;
            }
        }
    } catch (...) {
        try {
            ready.set_exception(std::current_exception());
        } catch (...) {
        }
    }
}

void StorageWorker::PostUi(std::function<void()> callback, std::stop_token request_stop) {
    std::function<void()> discarded;
    {
        std::lock_guard lock(m_callbackMutex);
        if (m_uiWindow == nullptr || m_stopping || request_stop.stop_requested()) {
            return;
        }
        const bool needs_wakeup = m_uiCallbacks.empty();
        m_uiCallbacks.push_back([callback = std::move(callback), request_stop] {
            if (!request_stop.stop_requested()) callback();
        });
        if (needs_wakeup && !::PostMessageW(m_uiWindow, AppConstants::kStorageWorkerResultMessage, 0, 0)) {
            // The next callback must be able to request a new wakeup.
            discarded = std::move(m_uiCallbacks.back());
            m_uiCallbacks.pop_back();
        }
    }
}

AppSettings StorageWorker::LoadSettings() {
    return Invoke([](Database &database) {
        return AppSettings::Load(database);
    });
}

void StorageWorker::SaveSettings(const AppSettings &settings) {
    Invoke([&settings](Database &database) {
        settings.Save(database);
    });
}

void StorageWorker::SaveSettingsAsync(AppSettings settings) {
    Enqueue([settings = std::move(settings)](Database &database, std::stop_token stop_token) {
        if (stop_token.stop_requested()) {
            return;
        }
        try {
            settings.Save(database);
        } catch (const std::exception &error) {
            ::OutputDebugStringA(error.what());
            ::OutputDebugStringA("\n");
        } catch (...) {
            ::OutputDebugStringA("Unable to save settings asynchronously\n");
        }
    });
}

bool StorageWorker::LoadSuppressClearAlert() {
    return Invoke([](Database &database) {
        return database.GetSetting(L"behavior.suppressClearAlert").value_or(L"0") == L"1";
    });
}

void StorageWorker::SaveSuppressClearAlert(bool enabled) {
    Invoke([enabled](Database &database) {
        database.SetSetting(L"behavior.suppressClearAlert", enabled ? L"1" : L"0");
    });
}

StorageWorker::IgnoreLists StorageWorker::LoadIgnoreLists() {
    return Invoke([](Database &database) {
        return IgnoreLists{
            database.GetList(IgnoreListKind::Applications),
            database.GetList(IgnoreListKind::Formats),
            database.GetList(IgnoreListKind::Regexps),
        };
    });
}

std::vector<std::wstring> StorageWorker::GetList(IgnoreListKind list) {
    return Invoke([list](Database &database) {
        return database.GetList(list);
    });
}

void StorageWorker::ReplaceList(IgnoreListKind list, const std::vector<std::wstring> &values) {
    Invoke([list, &values](Database &database) {
        database.ReplaceList(list, values);
    });
}

void StorageWorker::ResetIgnoredFormats() {
    Invoke([](Database &database) {
        database.ResetIgnoredFormats();
    });
}

void StorageWorker::SaveClipboardAsync(
    ClipboardSnapshot capture,
    int max_unpinned,
    Completion callback
) {
    std::size_t snapshot_bytes = sizeof(ClipboardSnapshot) +
        (capture.fingerprint.capacity() + capture.title.capacity() + capture.preview.capacity() +
         capture.application.capacity()) * sizeof(wchar_t) +
        capture.data.capacity() * sizeof(ClipboardFormatData);
    for (const auto &format : capture.data) {
        snapshot_bytes += format.name.capacity() * sizeof(wchar_t) + format.bytes.capacity();
    }
    Enqueue([this, capture = std::move(capture), max_unpinned, callback = std::move(callback)](
        Database &database,
        std::stop_token stop_token
    ) mutable {
        if (stop_token.stop_requested()) {
            return;
        }
        try {
            database.SaveClipboard(capture, max_unpinned);
            PostUi([callback = std::move(callback)]() mutable {
                if (callback) callback(true, {});
            });
        } catch (const std::exception &error) {
            PostUi([callback = std::move(callback), message = std::string(error.what())]() mutable {
                if (callback) callback(false, message);
            });
        } catch (...) {
            PostUi([callback = std::move(callback)]() mutable {
                if (callback) callback(false, "Unable to save clipboard history");
            });
        }
    }, snapshot_bytes);
}

void StorageWorker::SearchHistoryAsync(
    std::wstring query,
    int search_mode,
    int sort_by,
    bool pins_at_bottom,
    std::uint64_t generation,
    SearchCallback callback
) {
    std::stop_source search_stop;
    const auto request_stop = search_stop.get_token();

    Enqueue([this, query = std::move(query), search_mode, sort_by, pins_at_bottom,
             image_placeholder = Localization::Text(IDS_CONTENT_IMAGE),
             generation, callback = std::move(callback), request_stop](
        Database &database,
        std::stop_token worker_stop
    ) mutable {
        const auto cancelled = [&] {
            return worker_stop.stop_requested() || request_stop.stop_requested();
        };
        if (cancelled()) {
            return;
        }
        try {
            // Nonempty searches can scan full search documents or the FTS index.
            m_releaseWhenIdle |= !query.empty();
            auto items = database.SearchHistory(
                query,
                search_mode,
                sort_by,
                pins_at_bottom,
                cancelled,
                std::wstring_view(image_placeholder)
            );
            if (cancelled()) {
                return;
            }
            PostUi([callback = std::move(callback), generation, items = std::move(items)]() mutable {
                if (callback) callback(generation, std::move(items), {});
            }, request_stop);
        } catch (const std::exception &error) {
            PostUi([callback = std::move(callback), generation, message = std::string(error.what())]() mutable {
                if (callback) callback(generation, {}, message);
            }, request_stop);
        } catch (...) {
            PostUi([callback = std::move(callback), generation]() mutable {
                if (callback) callback(generation, {}, "Unable to search clipboard history");
            }, request_stop);
        }
    }, 0, std::move(search_stop));
}

void StorageWorker::GetItemAsync(sqlite3_int64 id, PayloadMode mode, ItemCallback callback) {
    Enqueue([this, id, mode, callback = std::move(callback)](
        Database &database,
        std::stop_token stop_token
    ) mutable {
        if (stop_token.stop_requested()) {
            return;
        }
        try {
            auto item = database.GetItem(id, mode);
            m_releaseWhenIdle |= item && HasLargePayload(*item);
            PostUi([callback = std::move(callback), item = std::move(item)]() mutable {
                if (callback) callback(std::move(item), {});
            });
        } catch (const std::exception &error) {
            PostUi([callback = std::move(callback), message = std::string(error.what())]() mutable {
                if (callback) callback(std::nullopt, message);
            });
        } catch (...) {
            PostUi([callback = std::move(callback)]() mutable {
                if (callback) callback(std::nullopt, "Unable to load clipboard item");
            });
        }
    });
}

std::optional<ClipboardItem> StorageWorker::GetItem(sqlite3_int64 id, PayloadMode mode) {
    return Invoke([this, id, mode](Database &database) {
        auto item = database.GetItem(id, mode);
        m_releaseWhenIdle |= item && HasLargePayload(*item);
        return item;
    });
}

std::vector<ClipboardItem> StorageWorker::GetPinnedItems(PayloadMode mode) {
    return Invoke([mode](Database &database) {
        return database.GetPinnedItems(mode);
    });
}

void StorageWorker::MarkCopied(sqlite3_int64 id) {
    // Fire-and-forget: UI must not block on storage (M-04). Same worker queue
    // preserves ordering ahead of a subsequent SearchHistoryAsync.
    Enqueue([id](Database &database, std::stop_token stop_token) {
        if (stop_token.stop_requested()) {
            return;
        }
        try {
            database.MarkCopied(id);
        } catch (const std::exception &error) {
            ::OutputDebugStringA(error.what());
            ::OutputDebugStringA("\n");
        } catch (...) {
        }
    });
}

void StorageWorker::DeleteItem(sqlite3_int64 id) {
    Enqueue([id](Database &database, std::stop_token stop_token) {
        if (stop_token.stop_requested()) {
            return;
        }
        try {
            database.DeleteItem(id);
        } catch (const std::exception &error) {
            ::OutputDebugStringA(error.what());
            ::OutputDebugStringA("\n");
        } catch (...) {
        }
    });
}

void StorageWorker::DeleteUnpinned() {
    // Sync: exit clear-on-quit and modal clear must finish before Stop drops jobs.
    Invoke([](Database &database) { database.DeleteUnpinned(); });
}

void StorageWorker::DeleteAll() {
    Invoke([](Database &database) { database.DeleteAll(); });
}

void StorageWorker::TogglePin(sqlite3_int64 id, std::wstring_view pin_key, bool pinned) {
    const std::wstring key(pin_key);
    Enqueue([id, key = std::move(key), pinned](Database &database, std::stop_token stop_token) {
        if (stop_token.stop_requested()) {
            return;
        }
        try {
            database.TogglePin(id, key, pinned);
        } catch (const std::exception &error) {
            ::OutputDebugStringA(error.what());
            ::OutputDebugStringA("\n");
        } catch (...) {
        }
    });
}

void StorageWorker::UpdatePinnedItem(
    sqlite3_int64 id,
    std::wstring_view pin_key,
    std::wstring_view title,
    std::wstring_view text
) {
    const std::wstring key(pin_key);
    const std::wstring owned_title(title);
    const std::wstring owned_text(text);
    Invoke([id, key = std::move(key), owned_title = std::move(owned_title),
            owned_text = std::move(owned_text)](Database &database) {
        database.UpdatePinnedItem(id, key, owned_title, owned_text);
    });
}

void StorageWorker::UpdatePinnedMetadata(
    sqlite3_int64 id,
    std::wstring_view pin_key,
    std::wstring_view title
) {
    const std::wstring key(pin_key);
    const std::wstring owned_title(title);
    Invoke([id, key = std::move(key), owned_title = std::move(owned_title)](Database &database) {
        database.UpdatePinnedMetadata(id, key, owned_title);
    });
}

void StorageWorker::RegenerateTitles(bool show_special_symbols) {
    Invoke([show_special_symbols](Database &database) {
        database.RegenerateTitles(show_special_symbols);
    });
}

void StorageWorker::TrimUnpinned(int max_unpinned) {
    Invoke([max_unpinned](Database &database) { database.TrimUnpinned(max_unpinned); });
}

sqlite3_int64 StorageWorker::CountItems() {
    return Invoke([](Database &database) { return database.CountItems(); });
}

std::uintmax_t StorageWorker::StorageBytes() {
    return Invoke([](Database &database) { return database.StorageBytes(); });
}
