#include "ThumbnailWorker.h"

#include "Constants.h"

#include <atlbase.h>

#include <memory>
#include <system_error>
#include <utility>

ThumbnailWorker::~ThumbnailWorker() {
    Stop();
}

void ThumbnailWorker::Start(HWND window) {
    std::lock_guard lock(m_jobMutex);
    if (window == nullptr || m_started) {
        return;
    }
    m_stopping = false;
    m_started = true;
    m_comAvailable.store(true, std::memory_order_release);
    m_uiWindow.store(window, std::memory_order_release);
}

void ThumbnailWorker::Stop() noexcept {
    {
        std::lock_guard lock(m_jobMutex);
        m_stopping = true;
        m_started = false;
        m_jobs.clear();
    }
    if (m_thread.joinable()) {
        m_thread.request_stop();
        m_jobCondition.notify_all();
        m_thread.join();
    }
    m_uiWindow.store(nullptr, std::memory_order_release);
    std::lock_guard lock(m_resultMutex);
    m_uiCallbacks.clear();
}

void ThumbnailWorker::SetUiWindow(HWND window) noexcept {
    m_uiWindow.store(window, std::memory_order_release);
    if (window == nullptr) {
        std::lock_guard lock(m_resultMutex);
        m_uiCallbacks.clear();
    }
}

void ThumbnailWorker::Submit(Request request, ResultCallback callback) {
    if (request.item_id <= 0 || !callback) {
        return;
    }
    {
        std::lock_guard lock(m_jobMutex);
        if (!m_started || m_uiWindow.load(std::memory_order_acquire) == nullptr) {
            return;
        }
        bool available = m_comAvailable.load(std::memory_order_acquire);
        if (available && !m_thread.joinable()) {
            try {
                m_thread = std::jthread([this](std::stop_token stop_token) {
                    ThreadMain(stop_token);
                });
            } catch (const std::system_error &) {
                ::OutputDebugStringA("Unable to start thumbnail worker thread\n");
                available = false;
            }
        }
        if (available) {
            // MainWindow submits generations in order and ignores stale results.
            if (!m_jobs.empty() && m_jobs.back().request.generation < request.generation) {
                m_jobs.clear();
            }
            m_jobs.push_back(Job{std::move(request), std::move(callback)});
            m_jobCondition.notify_one();
            return;
        }
    }
    PostResult(request.item_id, request.generation, std::nullopt, std::move(callback));
}

void ThumbnailWorker::DrainUiCallbacks() {
    std::deque<std::function<void()>> callbacks;
    {
        std::lock_guard lock(m_resultMutex);
        callbacks.swap(m_uiCallbacks);
    }
    for (auto &callback : callbacks) {
        if (callback) {
            callback();
        }
    }
}

void ThumbnailWorker::ThreadMain(std::stop_token stop_token) {
    const HRESULT com_result = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(com_result) && com_result != RPC_E_CHANGED_MODE) {
        m_comAvailable.store(false, std::memory_order_release);
        ::OutputDebugStringA("Thumbnail worker COM initialization failed\n");
        std::deque<Job> pending;
        {
            std::lock_guard lock(m_jobMutex);
            pending.swap(m_jobs);
        }
        for (auto &job : pending) {
            PostResult(
                job.request.item_id,
                job.request.generation,
                std::nullopt,
                std::move(job.callback)
            );
        }
        return;
    }
    m_comAvailable.store(true, std::memory_order_release);
    const bool com_initialized = SUCCEEDED(com_result);
    while (!stop_token.stop_requested()) {
        Job job;
        {
            std::unique_lock lock(m_jobMutex);
            m_jobCondition.wait(lock, [&] {
                return m_stopping || !m_jobs.empty();
            });
            if (m_stopping) {
                break;
            }
            job = std::move(m_jobs.front());
            m_jobs.pop_front();
        }
        if (stop_token.stop_requested()) {
            break;
        }
        std::optional<PreviewBitmap> bitmap;
        try {
            bitmap = DecodePreviewBitmap(
                job.request.item,
                job.request.maximum_width,
                job.request.maximum_height,
                stop_token
            );
        } catch (...) {
            ::OutputDebugStringA("Unable to decode history thumbnail\n");
        }
        if (stop_token.stop_requested()) {
            break;
        }
        PostResult(
            job.request.item_id,
            job.request.generation,
            std::move(bitmap),
            std::move(job.callback)
        );
    }
    if (com_initialized) {
        ::CoUninitialize();
    }
}

void ThumbnailWorker::PostResult(
    sqlite3_int64 item_id,
    std::uint64_t generation,
    std::optional<PreviewBitmap> bitmap,
    ResultCallback callback
) {
    const HWND window = m_uiWindow.load(std::memory_order_acquire);
    if (window == nullptr || !callback) {
        return;
    }
    {
        std::lock_guard lock(m_resultMutex);
        auto result = std::make_shared<std::optional<PreviewBitmap>>(std::move(bitmap));
        m_uiCallbacks.push_back([
            item_id,
            generation,
            result = std::move(result),
            callback = std::move(callback)
        ]() mutable {
            callback(item_id, generation, std::move(*result));
        });
    }
    ::PostMessageW(window, AppConstants::kThumbnailWorkerResultMessage, 0, 0);
}
