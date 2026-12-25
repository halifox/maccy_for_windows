#include "ClipboardRules.h"
#include "Database.h"
#include "HistoryRenderer.h"
#include "PreviewDecoder.h"

#include <shlobj.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

void Check(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

ClipboardFormatData Files(const std::vector<std::wstring> &paths) {
    DROPFILES header{};
    header.pFiles = sizeof(header);
    header.fWide = TRUE;
    std::wstring list;
    for (const auto &path : paths) {
        list += path;
        list += L'\0';
    }
    list += L'\0';
    ClipboardFormatData data{L"CF_HDROP", CF_HDROP};
    data.bytes.resize(sizeof(header) + list.size() * sizeof(wchar_t));
    std::memcpy(data.bytes.data(), &header, sizeof(header));
    std::memcpy(data.bytes.data() + sizeof(header), list.data(), list.size() * sizeof(wchar_t));
    return data;
}

ClipboardSnapshot Capture(ClipboardFormatData data, bool image = false) {
    ClipboardSnapshot capture;
    capture.fingerprint = L"test-files";
    capture.title = L"truncated title";
    capture.preview = L"truncated path";
    capture.has_files = true;
    capture.has_image = image;
    capture.data.push_back(std::move(data));
    return capture;
}

void CheckFileMetadata() {
    const std::vector<std::wstring> paths{
        L"C:\\目录\\archive; backup.zip",
        L"C:\\" + std::wstring(5000, L'a') + L"\\photo.png",
    };
    auto files = Files(paths);
    Check(ClipboardRules::DecodeDropPaths(files.bytes) == paths, "File boundaries were lost");
    Database database(L":memory:");
    database.SaveClipboard(Capture(files, true), 10);
    const auto history = database.SearchHistory(L"", 0, 0, false);
    Check(history.size() == 1, "File history was not saved");
    const auto &item = history.front();
    Check(item.file_paths == paths && item.data.empty(), "Metadata must contain complete paths only");
    AppSettings settings;
    HistoryRenderer renderer(settings);
    Check(renderer.DisplayText(item) == L"archive; backup.zip; photo.png", "History must show filenames");
    Check(!DecodePreviewBitmap(item, 20, 20, {}), "Multiple files should retain path preview");
    const auto preview = database.GetItem(item.id, PayloadMode::Preview);
    const auto full = database.GetItem(item.id, PayloadMode::Full);
    const auto metadata = database.GetItem(item.id);
    Check(preview && preview->file_paths == paths, "Preview paths were truncated");
    Check(metadata && metadata->file_paths == paths, "Single item metadata lost paths");
    Check(full && full->data.size() == 1 && full->data.front().bytes == files.bytes,
        "Original file clipboard data must be preserved for paste");
    database.TogglePin(item.id, L"a", true);
    const auto pinned = database.GetPinnedItems();
    Check(pinned.size() == 1 && pinned.front().file_paths == paths, "Pinned file paths were lost");
    files.bytes.resize(sizeof(DROPFILES) - 1);
    Check(ClipboardRules::DecodeDropPaths(files.bytes).empty(), "Truncated file list was accepted");

    DROPFILES header{};
    header.pFiles = sizeof(header);
    const char ansi[] = "C:\\data\\report.docx\0";
    std::vector<unsigned char> bytes(sizeof(header) + sizeof(ansi));
    std::memcpy(bytes.data(), &header, sizeof(header));
    std::memcpy(bytes.data() + sizeof(header), ansi, sizeof(ansi));
    Check(ClipboardRules::DecodeDropPaths(bytes) == std::vector<std::wstring>{L"C:\\data\\report.docx"},
        "ANSI file lists must remain supported");
}

void CheckSearchHistory() {
    Database database(L":memory:");
    auto first = Capture(Files({L"C:\\QX.txt"}));
    first.title = L"MiXeD a.b a--[";
    auto second = Capture(Files({L"C:\\report.txt"}));
    second.fingerprint = L"second-test-file";
    second.title = L"axb";
    database.SaveClipboard(first, 10);
    database.SaveClipboard(second, 10);
    database.SaveClipboard(first, 10);

    const auto exact = database.SearchHistory(L"mIxEd", 0, 0, false);
    Check(exact.size() == 1 && exact.front().title == first.title, "Exact search must ignore case");
    const auto path = database.SearchHistory(L"qX", 0, 0, false);
    Check(path.size() == 1 && path.front().id == exact.front().id, "Short queries must search full file paths");
    const auto fuzzy = database.SearchHistory(L"MxD", 1, 0, false);
    Check(fuzzy.size() == 1 && fuzzy.front().id == exact.front().id, "Fuzzy search must ignore case");

    const auto empty = database.SearchHistory(L"", 1, 2, false);
    Check(empty.size() == 2 && empty.front().id == exact.front().id && empty.front().copy_count == 2,
        "Empty searches must use the requested sort order");
    database.TogglePin(empty.back().id, L"a", true);
    const auto pins_first = database.SearchHistory(L"", 3, 2, false);
    const auto pins_last = database.SearchHistory(L"", 3, 2, true);
    Check(pins_first.size() == 2 && pins_first.front().pinned &&
        pins_last.size() == 2 && pins_last.back().pinned, "Empty searches must respect pin placement");

    const auto mixed_exact = database.SearchHistory(L"a.b", 3, 0, false);
    Check(mixed_exact.size() == 1 && mixed_exact.front().id == exact.front().id,
        "Mixed search must prefer literal matches");
    const auto mixed_regex = database.SearchHistory(L"^a.b$", 3, 0, false);
    Check(mixed_regex.size() == 1 && mixed_regex.front().id == empty.back().id,
        "Mixed search must try regex when exact search misses");
    const auto mixed_fuzzy = database.SearchHistory(L"A[", 3, 0, false);
    Check(mixed_fuzzy.size() == 1 && mixed_fuzzy.front().id == exact.front().id,
        "Mixed search must try fuzzy matching after an invalid regex");
}

void CheckDisplaySearchHistory() {
    Database database(L":memory:");
    constexpr std::wstring_view placeholder = L"[Image]";
    auto titled = Capture(Files({LR"(C:\report.txt)"}));
    titled.preview = L"needle " + std::wstring(4000, L'x');
    database.SaveClipboard(titled, 10);

    ClipboardSnapshot fallback;
    fallback.fingerprint = L"empty-title";
    fallback.preview = L"Fallback text";
    fallback.data.push_back({L"CF_DIB", CF_DIB, {1, 2, 3}});
    database.SaveClipboard(fallback, 10);
    fallback.fingerprint = L"placeholder-title";
    fallback.title = placeholder;
    fallback.has_image = true;
    database.SaveClipboard(fallback, 10);

    const auto original = database.SearchHistory(L"needle", 0, 0, false);
    Check(original.size() == 1 && original.front().preview == titled.preview,
        "Default searches must preserve matching previews");
    database.TogglePin(original.front().id, L"a", true);
    const auto list = database.SearchHistory(L"", 0, 0, false, {}, placeholder);
    Check(list.size() == 3 && list.front().pinned && list.front().preview.empty() &&
        list.front().file_paths == std::vector<std::wstring>{LR"(C:\report.txt)"},
        "Compact list must preserve pinned file metadata and omit unused previews");
    Check(list[1].preview == fallback.preview && list[2].preview == fallback.preview,
        "Compact list must preserve preview fallbacks for missing and placeholder titles");

    for (int mode = 0; mode <= 3; ++mode) {
        const auto matches = database.SearchHistory(L"needle", mode, 0, false, {}, placeholder);
        Check(matches.size() == 1 && matches.front().id == original.front().id &&
            matches.front().preview.empty(), "Compact searches must match before dropping previews");
        const auto fallbacks = database.SearchHistory(L"Fallback", mode, 0, false, {}, placeholder);
        Check(fallbacks.size() == 2 && fallbacks.front().preview == fallback.preview &&
            fallbacks.back().preview == fallback.preview, "Compact search lost a matched preview fallback");
    }
}

void CheckRepeatedImageQueries() {
    Database database(L":memory:");
    ClipboardSnapshot image;
    image.fingerprint = L"first-image";
    image.title = L"First image";
    image.has_image = true;
    image.data.push_back({L"CF_DIB", CF_DIB, {1, 2, 3}});
    database.SaveClipboard(image, 10);
    image.fingerprint = L"second-image";
    image.title = L"Second image";
    image.data.front().bytes = {4, 5, 6};
    database.SaveClipboard(image, 10);

    const auto history = database.SearchHistory(L"", 0, 0, false);
    Check(history.size() == 2, "Both images must be saved");
    Check(!database.GetItem(0, PayloadMode::Preview), "Unknown image must miss");
    const auto first = database.GetItem(history.back().id, PayloadMode::Preview);
    Check(first && first->title == L"First image" && first->data.size() == 1 &&
        first->data.front().bytes == std::vector<unsigned char>{1, 2, 3}, "First preview query returned the wrong image");
    const auto second = database.GetItem(history.front().id, PayloadMode::Preview);
    Check(second && second->title == L"Second image" && second->data.size() == 1 &&
        second->data.front().bytes == image.data.front().bytes, "Reused preview query returned the wrong image");
    database.DeleteItem(first->id);
    Check(!database.GetItem(first->id, PayloadMode::Preview), "Deleted image must miss");
}

struct TemporaryFile {
    std::filesystem::path path;
    TemporaryFile() {
        wchar_t directory[MAX_PATH]{};
        wchar_t filename[MAX_PATH]{};
        Check(GetTempPathW(MAX_PATH, directory) != 0, "Cannot find temporary directory");
        Check(GetTempFileNameW(directory, L"mcy", 0, filename) != 0, "Cannot create temporary file");
        path = filename;
    }
    ~TemporaryFile() {
        std::error_code error;
        std::filesystem::remove(path, error);
    }
};

void CheckExactSearchAfterWarmup() {
    TemporaryFile file;
    Database database(file.path);
    auto capture = Capture(Files({LR"(C:\pathneedle.txt)"}));
    capture.title = L"titleneedle";
    capture.preview = L"previewneedle";
    capture.has_text = true;
    ClipboardFormatData text{L"CF_UNICODETEXT", CF_UNICODETEXT};
    constexpr wchar_t body[] = L"bodyneedle \U0001F600x";
    text.bytes.resize(sizeof(body));
    std::memcpy(text.bytes.data(), body, sizeof(body));
    capture.data.push_back(std::move(text));
    database.SaveClipboard(capture, 10);

    const auto search = [&](std::wstring_view query, int mode = 0) {
        return database.SearchHistory(query, mode, 0, false);
    };
    const auto warm = search(L"bodyneedle");
    Check(warm.size() == 1, "Exact warmup must find a body-only term");
    const auto id = warm.front().id;
    const auto finds = [&](std::wstring_view query, int mode = 0) {
        const auto result = search(query, mode);
        return result.size() == 1 && result.front().id == id;
    };
    Check(finds(L"TITLEneedle"), "Warm exact search lost a title-only term");
    Check(finds(L"previewneedle"), "Warm exact search lost a preview-only term");
    Check(finds(L"bodyneedle"), "Warm exact search lost a body-only term");
    Check(finds(L"pathneedle"), "Warm exact search lost a path-only term");

    auto extra = Capture(Files({LR"(C:\localfile.txt)"}));
    extra.fingerprint = L"local-write";
    extra.title = L"localneedle";
    database.SaveClipboard(extra, 10);
    const auto local = search(L"localneedle");
    Check(local.size() == 1, "Exact search must see writes on its own connection");
    database.DeleteItem(local.front().id);
    Check(search(L"localneedle").empty(), "Exact search returned a deleted item");

    Database writer(file.path);
    writer.UpdatePinnedMetadata(id, L"a", L"committedneedle");
    Check(finds(L"committedneedle"), "Exact search must see a title committed by another connection");
    Check(search(L"titleneedle").empty(), "Exact search kept an old title after another connection committed");

    int cancellation_checks = 0;
    const auto cancelled = database.SearchHistory(L"committedneedle", 0, 0, false, [&] {
        return ++cancellation_checks >= 2;
    });
    Check(cancellation_checks >= 2 && cancelled.empty(), "Cancelled exact search returned results");
    Check(finds(L"committedneedle"), "Cancellation affected a subsequent exact search");

    {
        const auto transaction = database.BeginTransaction();
        database.UpdatePinnedMetadata(id, L"a", L"uncommittedneedle");
        Check(finds(L"uncommittedneedle"), "Exact search must see its own transaction's title");
    }
    Check(search(L"uncommittedneedle").empty(), "Exact search kept a rolled-back title");
    Check(finds(L"committedneedle"), "Exact search lost the restored title after rollback");

    auto decoy = Capture(Files({LR"(C:\other.txt)"}));
    decoy.fingerprint = L"fuzzy-decoy";
    decoy.title = L"\U0001F600-x";
    database.SaveClipboard(decoy, 10);
    constexpr std::wstring_view short_query = L"\U0001F600X";
    static_assert(short_query.size() == 3);
    // FTS trigrams count code points. The mixed search must stop at the literal match.
    Check(finds(short_query, 3), "Mixed search must prefer the body-only two-code-point match");
    Check(finds(short_query), "Exact search must find the body-only two-code-point match");
}

void CheckExactSearchAgainstUncached() {
    Database database(L":memory:");
    const auto save = [&](const wchar_t *key, const wchar_t *title, const wchar_t *preview,
                          const wchar_t *path, std::wstring_view body = {}) {
        auto capture = Capture(Files({path}));
        capture.fingerprint = key;
        capture.title = title;
        capture.preview = preview;
        if (!body.empty()) {
            ClipboardFormatData text{L"CF_UNICODETEXT", CF_UNICODETEXT};
            text.bytes.resize(body.size() * sizeof(wchar_t));
            std::memcpy(text.bytes.data(), body.data(), text.bytes.size());
            capture.data.push_back(std::move(text));
            capture.has_text = true;
        }
        database.SaveClipboard(capture, 10);
    };
    save(L"warm", L"bbb", L"bbbbb", LR"(C:\first.txt)");
    save(L"warm-title", L"bbbbb", L"ababa", LR"(C:\fifth.txt)");
    save(L"title", L"aaa bbb", L"plain", LR"(C:\second.txt)");
    save(L"body", L"other", L"plain", LR"(C:\abbba.txt)", L"babab");
    save(L"split", L"aa", L"bb", LR"(C:\fourth.txt)");

    const auto history = database.SearchHistory(L"", 0, 0, false);
    for (const auto &item : history) {
        if (item.title == L"aaa bbb") database.TogglePin(item.id, L"a", true);
        if (item.title == L"bbb") database.MarkCopied(item.id);
    }
    // The warmup matches one short-titled item's preview and another item's title.
    // The latter item's preview must still contribute the trigram "aba".
    Check(database.SearchHistory(L"bbbbb", 0, 0, false).size() == 2, "Exact warmup failed");

    for (int length = 3; length <= 5; ++length) {
        for (unsigned mask = 0; mask < (1u << length); ++mask) {
            std::wstring query(length, L'a');
            for (int bit = 0; bit < length; ++bit) {
                if ((mask & (1u << bit)) != 0) query[bit] = L'b';
            }
            for (const bool pins_at_bottom : {false, true}) {
                constexpr std::wstring_view image_placeholder = L"[Image]";
                const std::optional<std::wstring_view> placeholder = pins_at_bottom
                    ? std::optional{image_placeholder} : std::nullopt;
                const auto hot = database.SearchHistory(query, 0, 2, pins_at_bottom, {}, placeholder);
                const auto uncached = [&] {
                    const auto transaction = database.BeginTransaction();
                    return database.SearchHistory(query, 0, 2, pins_at_bottom, {}, placeholder);
                }();
                if (query == L"aabb") {
                    Check(hot.empty(), "Exact search must keep title and preview boundaries");
                }
                Check(hot.size() == uncached.size(), "Hot and uncached exact result counts differ");
                for (size_t index = 0; index < hot.size(); ++index) {
                    Check(hot[index].id == uncached[index].id, "Hot and uncached exact result order differs");
                    Check(hot[index].preview == uncached[index].preview, "Hot and uncached exact previews differ");
                    Check(hot[index].file_paths == uncached[index].file_paths, "Hot and uncached exact paths differ");
                }
            }
        }
    }
}

void CheckReadOnlyDatabase() {
    TemporaryFile file;
    Database writer(file.path);
    Database reader(file.path, Database::OpenMode::ReadOnly);
    const auto capture = Capture(Files({LR"(C:\report.txt)"}));
    writer.SaveClipboard(capture, 10);
    const auto history = reader.SearchHistory(L"", 0, 0, false);
    Check(history.size() == 1, "Read-only database must see committed WAL writes");
    const auto item = reader.GetItem(history.front().id, PayloadMode::Preview);
    Check(item && item->file_paths == std::vector<std::wstring>{LR"(C:\report.txt)"},
        "Read-only connection must read preview data");
    reader.ReleaseMemory();
    bool write_rejected = false;
    try {
        reader.SetSetting(L"read-only-test", L"1");
    } catch (const std::runtime_error &) {
        write_rejected = true;
    }
    Check(write_rejected, "Read-only database must reject writes");
}

void CheckImagePreview() {
    BITMAPINFOHEADER info{};
    info.biSize = sizeof(info);
    info.biWidth = 4;
    info.biHeight = 2;
    info.biPlanes = 1;
    info.biBitCount = 24;
    info.biSizeImage = 24;
    BITMAPFILEHEADER file{};
    file.bfType = 0x4D42;
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = file.bfOffBits + info.biSizeImage;
    std::vector<unsigned char> pixels(info.biSizeImage, 128);
    TemporaryFile image;
    {
        std::ofstream output(image.path, std::ios::binary);
        output.write(reinterpret_cast<const char *>(&file), sizeof(file));
        output.write(reinterpret_cast<const char *>(&info), sizeof(info));
        output.write(reinterpret_cast<const char *>(pixels.data()), pixels.size());
        Check(output.good(), "Cannot write test image");
    }
    Database database(L":memory:");
    database.SaveClipboard(Capture(Files({image.path.wstring()})), 10);
    const auto history = database.SearchHistory(L"", 0, 0, false);
    const auto item = database.GetItem(history.front().id, PayloadMode::Preview);
    auto bitmap = DecodePreviewBitmap(*item, 2, 2, {});
    Check(bitmap && bitmap->handle && bitmap->width == 2 && bitmap->height == 1,
        "Image files must preview with aspect ratio preserved");
    AppSettings settings;
    HistoryRenderer renderer(settings);
    Check(renderer.DisplayText(*item) == image.path.filename().wstring(), "Image files must show filenames");
    std::stop_source cancelled;
    cancelled.request_stop();
    Check(!DecodePreviewBitmap(*item, 2, 2, cancelled.get_token()), "Cancelled decoding must stop");

    ClipboardItem screenshot;
    screenshot.has_image = true;
    ClipboardFormatData dib{L"CF_DIB", CF_DIB};
    dib.bytes.resize(sizeof(info) + pixels.size());
    std::memcpy(dib.bytes.data(), &info, sizeof(info));
    std::memcpy(dib.bytes.data() + sizeof(info), pixels.data(), pixels.size());
    screenshot.data.push_back(std::move(dib));
    Check(DecodePreviewBitmap(screenshot, 2, 2, {}).has_value(), "Direct image preview regressed");

    std::filesystem::remove(image.path);
    Check(!DecodePreviewBitmap(*item, 2, 2, {}), "Missing images must fall back to paths");
    { std::ofstream output(image.path); output << "ordinary document"; }
    Check(!DecodePreviewBitmap(*item, 2, 2, {}), "Non-image files must retain path preview");
}

} // namespace

int main() {
    const HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(result)) return 1;
    int exit_code = 0;
    try {
        CheckFileMetadata();
        CheckSearchHistory();
        CheckDisplaySearchHistory();
        CheckExactSearchAfterWarmup();
        CheckExactSearchAgainstUncached();
        CheckRepeatedImageQueries();
        CheckReadOnlyDatabase();
        CheckImagePreview();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        exit_code = 1;
    }
    CoUninitialize();
    return exit_code;
}
