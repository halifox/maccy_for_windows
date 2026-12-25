#include "Database.h"
#include "Settings.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr int kItemCount = 1000;
constexpr int kQueryCount = 100;
constexpr int kSparseStride = kItemCount / kQueryCount;
constexpr size_t kPreviewLength = 4096;
constexpr std::wstring_view kFixedMarker = L"body-first-match";
constexpr std::wstring_view kCommonMarker = L"body-common-match";

std::wstring IndexedMarker(std::wstring_view prefix, int index) {
    return std::wstring(prefix) + std::to_wstring(1000 + index) + L"!";
}

void SeedHistory(const Database &database) {
    for (int index = 0; index < kItemCount; ++index) {
        ClipboardSnapshot snapshot;
        snapshot.title = L"Clipboard item " + std::to_wstring(index);
        snapshot.fingerprint = snapshot.title;
        snapshot.application = L"notepad.exe";
        snapshot.has_text = true;
        snapshot.preview.assign(kPreviewLength, static_cast<wchar_t>(L'a' + index % 26));
        snapshot.preview.replace(3000, kCommonMarker.size(), kCommonMarker);
        std::wstring body = snapshot.preview;
        if (index % kSparseStride == 0) {
            body += L' ';
            body += IndexedMarker(L"body-sparse-", index / kSparseStride);
        }
        if (index == kItemCount - 1) {
            body += L' ';
            body += kFixedMarker;
        }
        ClipboardFormatData &text = snapshot.data.emplace_back();
        text.name = L"CF_UNICODETEXT";
        text.format = CF_UNICODETEXT;
        text.bytes.resize((body.size() + 1) * sizeof(wchar_t));
        std::memcpy(text.bytes.data(), body.c_str(), text.bytes.size());
        database.SaveClipboard(snapshot, kItemCount - 1);
        if (index == 0) {
            // SaveClipboard caps unpinned history at 999 entries.
            database.TogglePin(1, L"a", true);
        }
    }
}

double TimeSearch(const Database &database, std::wstring_view query, size_t expected_count) {
    using Clock = std::chrono::steady_clock;
    constexpr std::wstring_view image_placeholder = L"Image";
    const auto start = Clock::now();
    const auto items = database.SearchHistory(query, static_cast<int>(SearchMode::Exact),
        0, false, {}, image_placeholder);
    const auto elapsed = Clock::now() - start;
    if (items.size() != expected_count) {
        const std::wstring description = query.empty() ? L"<empty>" : std::wstring(query);
        std::wcerr << L"Query " << description << L" returned " << items.size()
                   << L" results, expected " << expected_count << L'\n';
        throw std::runtime_error("Unexpected search result count");
    }
    return std::chrono::duration<double, std::milli>(elapsed).count();
}

void Report(std::string_view label, std::vector<double> times) {
    std::sort(times.begin(), times.end());
    const size_t middle = times.size() / 2;
    const double median = (times[(times.size() - 1) / 2] + times[middle]) / 2.0;
    const double total = std::accumulate(times.begin(), times.end(), 0.0);
    std::cout << label << " (" << times.size() << " queries)  median " << median
              << " ms  total " << total << " ms\n";
}

} // namespace

int main() {
    try {
        Database database(std::filesystem::path(L":memory:"));
        SeedHistory(database);
        std::cout << std::fixed << std::setprecision(6);
        Report("First search", {TimeSearch(database, kFixedMarker, 1)});

        std::vector<double> misses;
        std::vector<double> sparse_hits;
        for (int index = 0; index < kQueryCount; ++index) {
            misses.push_back(TimeSearch(database, IndexedMarker(L"body-absent-", index), 0));
        }
        Report("No matches", std::move(misses));
        for (int index = 0; index < kQueryCount; ++index) {
            sparse_hits.push_back(TimeSearch(database, IndexedMarker(L"body-sparse-", index), 1));
        }
        Report("Sparse body matches", std::move(sparse_hits));

        std::vector<double> all_hits;
        std::vector<double> cleared;
        for (int index = 0; index < 5; ++index) {
            all_hits.push_back(TimeSearch(database, kCommonMarker, kItemCount));
            cleared.push_back(TimeSearch(database, L"", kItemCount));
        }
        Report("All rows match", std::move(all_hits));
        Report("Cleared search", std::move(cleared));
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
