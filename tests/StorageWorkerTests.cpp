#include "StorageWorker.h"

#include <iostream>
#include <stdexcept>

namespace {

void Check(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

struct TemporaryDatabase {
    std::filesystem::path path;

    TemporaryDatabase() {
        wchar_t directory[MAX_PATH]{};
        wchar_t filename[MAX_PATH]{};
        const DWORD length = GetTempPathW(MAX_PATH, directory);
        Check(length != 0 && length < MAX_PATH, "Cannot find temporary directory");
        Check(GetTempFileNameW(directory, L"mcy", 0, filename) != 0, "Cannot create temporary file");
        path = filename;
    }

    ~TemporaryDatabase() {
        std::error_code error;
        std::filesystem::remove(path, error);
    }
};

struct MessageWindow {
    HWND window = CreateWindowExW(0, L"STATIC", nullptr, 0, 0, 0, 0, 0,
                                  HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);

    ~MessageWindow() { if (window) DestroyWindow(window); }

    unsigned Drain(StorageWorker &worker) const {
        unsigned wakeups = 0;
        MSG message{};
        while (PeekMessageW(&message, window, AppConstants::kStorageWorkerResultMessage,
                            AppConstants::kStorageWorkerResultMessage, PM_REMOVE)) {
            ++wakeups;
            worker.DrainUiCallbacks();
        }
        return wakeups;
    }
};

void CheckSearchScheduling() {
    TemporaryDatabase database;
    MessageWindow first;
    MessageWindow second;
    Check(first.window && second.window, "Cannot create message windows");
    std::vector<int> callbacks;
    StorageWorker worker(database.path);
    worker.Start();
    worker.SetUiWindow(first.window);

    const auto search = [&](int generation) {
        worker.SearchHistoryAsync(L"needle", 0, 2, false, generation,
            [&, generation](std::uint64_t actual, std::vector<ClipboardItem> items, std::string error) {
                Check(actual == static_cast<std::uint64_t>(generation) && error.empty(), "Search failed");
                Check(items.size() == 2 && items[0].title == L"first needle" &&
                      items[1].title == L"second needle", "Search did not observe writes in order");
                callbacks.push_back(generation);
            });
    };
    const auto save = [&](const wchar_t *title, int callback_id) {
        ClipboardSnapshot capture;
        capture.fingerprint = title;
        capture.title = title;
        capture.has_text = true;
        capture.data.push_back({L"CF_UNICODETEXT", CF_UNICODETEXT, {'a', 0, 0, 0}});
        worker.SaveClipboardAsync(std::move(capture), 10, [&, callback_id](bool success, std::string) {
            Check(success, "Save failed");
            callbacks.push_back(callback_id);
        });
    };

    save(L"first needle", -1);
    search(1);
    Check(worker.CountItems() == 1, "First write must precede synchronous read");
    save(L"second needle", -2);
    for (int generation = 2; generation <= 40; ++generation) search(generation);
    save(L"first needle", -3);
    search(41);
    Check(worker.CountItems() == 2, "Interleaved writes must finish before synchronous read");
    Check(first.Drain(worker) == 1, "Expected one wakeup for the accumulated callbacks");
    Check(callbacks == std::vector<int>{-1, -2, -3, 41}, "Unexpected callback order or obsolete search");

    search(42);
    worker.CountItems();
    worker.SetUiWindow(second.window);
    Check(first.Drain(worker) == 1, "Expected an old wakeup on the first window");
    Check(callbacks.back() == 41, "Window switch must discard previously queued callbacks");
    search(43);
    worker.CountItems();
    Check(second.Drain(worker) == 1 && callbacks.back() == 43, "Replacement window must receive a new wakeup");
}

} // namespace

int main() {
    try {
        CheckSearchScheduling();
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
