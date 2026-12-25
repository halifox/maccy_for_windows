#include "Database.h"
#include "ClipboardRules.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <clocale>
#include <cwctype>
#include <cstring>
#include <limits>
#include <regex>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>

#include <shellapi.h>
#include <shlobj.h>

#ifndef MACCY_DB_CACHE_KIB
#define MACCY_DB_CACHE_KIB 256
#endif
#ifndef MACCY_PREVIEW_DB_CACHE_KIB
#define MACCY_PREVIEW_DB_CACHE_KIB 128
#endif

namespace {

bool HasThreeCodePoints(std::wstring_view text) {
    int count = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] >= 0xD800 && text[i] <= 0xDBFF && i + 1 < text.size() &&
            text[i + 1] >= 0xDC00 && text[i + 1] <= 0xDFFF) {
            ++i;
        }
        if (++count == 3) {
            return true;
        }
    }
    return false;
}

size_t TrigramHash(wchar_t a, wchar_t b, wchar_t c, size_t bitmap_size) {
    const auto key = (std::uint64_t(a) << 32) | (std::uint64_t(b) << 16) | std::uint64_t(c);
    // Use the high bits of the mixed key for the power-of-two bitmap.
    return static_cast<size_t>((key * 0x9e3779b97f4a7c15ULL) >> (64 - std::bit_width(bitmap_size - 1)));
}

std::runtime_error MakeSqliteError(sqlite3 *db, const char *operation) {
    std::string message = operation;
    if (db != nullptr) {
        message += ": ";
        message += sqlite3_errmsg(db);
    }
    return std::runtime_error(message);
}

class Statement {
public:
    Statement(sqlite3 *db, const char *sql, sqlite3_stmt **cache = nullptr) : m_cached(cache != nullptr) {
        if (cache != nullptr && *cache != nullptr) {
            m_statement = *cache;
            return;
        }
        const int result = sqlite3_prepare_v2(db, sql, -1, &m_statement, nullptr);
        if (result != SQLITE_OK) {
            throw MakeSqliteError(db, "Unable to prepare SQLite statement");
        }
        if (cache != nullptr) {
            *cache = m_statement;
        }
    }

    ~Statement() {
        if (m_cached) {
            sqlite3_reset(m_statement);
            sqlite3_clear_bindings(m_statement);
        } else {
            sqlite3_finalize(m_statement);
        }
    }

    Statement(const Statement &) = delete;
    Statement &operator=(const Statement &) = delete;

    sqlite3_stmt *get() const noexcept { return m_statement; }

private:
    bool m_cached;
    sqlite3_stmt *m_statement = nullptr;
};

void CheckSqliteResult(sqlite3 *db, int result, const char *operation) {
    if (result != SQLITE_OK) {
        throw MakeSqliteError(db, operation);
    }
}

void BindText16(sqlite3 *db, sqlite3_stmt *statement, int index, std::wstring_view text) {
    if (text.size() > static_cast<size_t>(std::numeric_limits<int>::max() / sizeof(wchar_t))) {
        throw std::runtime_error("Text value is too large");
    }

    const int byte_count = static_cast<int>(text.size() * sizeof(wchar_t));
    CheckSqliteResult(
        db,
        sqlite3_bind_text16(statement, index, text.data(), byte_count, SQLITE_TRANSIENT),
        "Unable to bind SQLite text"
    );
}

std::wstring ColumnText16(sqlite3_stmt *statement, int column) {
    const auto *text = static_cast<const wchar_t *>(sqlite3_column_text16(statement, column));
    const int bytes = sqlite3_column_bytes16(statement, column);
    if (text == nullptr || bytes <= 0) {
        return {};
    }
    return std::wstring(text, static_cast<size_t>(bytes) / sizeof(wchar_t));
}

sqlite3_int64 CurrentUnixMilliseconds() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

std::optional<double> FuzzyScore(std::wstring_view text, std::wstring_view lower_pattern) {
    if (text.size() < lower_pattern.size()) {
        return std::nullopt;
    }

    const std::wstring lower_text = ClipboardRules::Lower(text);
    size_t text_index = 0;
    size_t last_match = 0;
    size_t gaps = 0;

    for (const wchar_t expected : lower_pattern) {
        const size_t found = lower_text.find(expected, text_index);
        if (found == std::wstring::npos) {
            return std::nullopt;
        }
        if (found > last_match && text_index != 0) {
            gaps += found - last_match;
        }
        last_match = found;
        text_index = found + 1;
    }

    return static_cast<double>(gaps) /
        static_cast<double>(std::max<size_t>(1, lower_text.size()));
}

void BindBlob(
    sqlite3 *db,
    sqlite3_stmt *statement,
    int index,
    const std::vector<unsigned char> &bytes
) {
    CheckSqliteResult(
        db,
        sqlite3_bind_blob64(
            statement,
            index,
            bytes.data(),
            static_cast<sqlite3_uint64>(bytes.size()),
            SQLITE_TRANSIENT
        ),
        "Unable to bind SQLite blob"
    );
}

std::vector<unsigned char> ColumnBlob(sqlite3_stmt *statement, int column) {
    const int byte_count = sqlite3_column_bytes(statement, column);
    if (byte_count <= 0) {
        return {};
    }
    const auto *bytes = static_cast<const unsigned char *>(sqlite3_column_blob(statement, column));
    if (bytes == nullptr) {
        return {};
    }
    return {bytes, bytes + byte_count};
}

ClipboardItem ReadItemMetadata(sqlite3_stmt *statement) {
    ClipboardItem item;
    item.id = sqlite3_column_int64(statement, 0);
    item.title = ColumnText16(statement, 1);
    item.preview = ColumnText16(statement, 2);
    item.application = ColumnText16(statement, 3);
    item.pin = ColumnText16(statement, 4);
    item.pinned = sqlite3_column_int(statement, 5) != 0;
    item.first_copied_at = sqlite3_column_int64(statement, 6);
    item.copied_at = sqlite3_column_int64(statement, 7);
    item.copy_count = sqlite3_column_int(statement, 8);
    item.has_text = sqlite3_column_int(statement, 9) != 0;
    item.has_image = sqlite3_column_int(statement, 10) != 0;
    item.has_files = sqlite3_column_int(statement, 11) != 0;
    return item;
}

std::wstring MakeFtsPhrase(std::wstring_view query) {
    std::wstring result = L"\"";
    for (const wchar_t character : query) {
        result += character;
        if (character == L'\"') {
            result += L'\"';
        }
    }
    result += L"\"";
    return result;
}

} // namespace

Database::Transaction::Transaction(const Database& database)
    : m_database(&database) {
    m_database->Exec("BEGIN IMMEDIATE;");
}

Database::Transaction::~Transaction() {
    if (m_database != nullptr && !m_committed) {
        try {
            m_database->Exec("ROLLBACK;");
        } catch (...) {
        }
    }
}

Database::Transaction::Transaction(Transaction&& other) noexcept
    : m_database(other.m_database), m_committed(other.m_committed) {
    other.m_database = nullptr;
    other.m_committed = true;
}

Database::Transaction& Database::Transaction::operator=(Transaction&& other) noexcept {
    if (this != &other) {
        if (m_database != nullptr && !m_committed) {
            try {
                m_database->Exec("ROLLBACK;");
            } catch (...) {
            }
        }
        m_database = other.m_database;
        m_committed = other.m_committed;
        other.m_database = nullptr;
        other.m_committed = true;
    }
    return *this;
}

void Database::Transaction::Commit() {
    if (m_database == nullptr || m_committed) {
        return;
    }
    m_database->Exec("COMMIT;");
    m_committed = true;
}

Database::Database(const std::filesystem::path &path, OpenMode mode)
    : m_path(path) {
    const bool read_only = mode == OpenMode::ReadOnly;
    int result;
    if (read_only) {
        const auto utf8_path = path.u8string();
        result = sqlite3_open_v2(reinterpret_cast<const char *>(utf8_path.c_str()),
            &m_db, SQLITE_OPEN_READONLY, nullptr);
    } else {
        const auto parent = path.parent_path();
        if (!parent.empty()) {
            std::filesystem::create_directories(parent);
        }
        result = sqlite3_open16(path.c_str(), &m_db);
    }
    if (result != SQLITE_OK) {
        const auto error = MakeSqliteError(m_db, "Unable to open SQLite database");
        sqlite3_close(m_db);
        m_db = nullptr;
        throw error;
    }

    try {
        Exec("PRAGMA busy_timeout = 5000;");
        const int cache_kib = read_only ? MACCY_PREVIEW_DB_CACHE_KIB : MACCY_DB_CACHE_KIB;
        static_assert(MACCY_DB_CACHE_KIB > 0 && MACCY_PREVIEW_DB_CACHE_KIB > 0);
        Exec("PRAGMA cache_size = -" + std::to_string(cache_kib) + ";");
        if (read_only) {
            return;
        }
        Exec("PRAGMA foreign_keys = ON;");
        Exec("PRAGMA auto_vacuum = INCREMENTAL;");
        Exec("PRAGMA journal_mode = WAL;");
        Exec("PRAGMA synchronous = NORMAL;");
        Exec("PRAGMA temp_store = MEMORY;");
        Exec(
            "CREATE TABLE IF NOT EXISTS app_state ("
            "key TEXT PRIMARY KEY,"
            "value TEXT NOT NULL"
            ");"
        );
        Exec(
            "CREATE TABLE IF NOT EXISTS ignored_apps ("
            "value TEXT PRIMARY KEY"
            ");"
        );
        Exec(
            "CREATE TABLE IF NOT EXISTS ignored_formats ("
            "value TEXT PRIMARY KEY"
            ");"
        );
        Exec(
            "CREATE TABLE IF NOT EXISTS ignored_regexps ("
            "value TEXT PRIMARY KEY"
            ");"
        );
        CreateHistoryTables();
        if (!GetSetting(L"defaults.ignoredFormatsInitialized")) {
            ReplaceList(IgnoreListKind::Formats, ClipboardRules::DefaultIgnoredFormats());
            SetSetting(L"defaults.ignoredFormatsInitialized", L"1");
        }
    } catch (...) {
        sqlite3_close(m_db);
        m_db = nullptr;
        throw;
    }
}

Database::~Database() {
    sqlite3_finalize(m_getItemStatement);
    sqlite3_finalize(m_imagePreviewStatement);
    if (m_db != nullptr) {
        sqlite3_close(m_db);
    }
}

void Database::ReleaseMemory() const noexcept {
    sqlite3_db_release_memory(m_db);
}

void Database::CreateHistoryTables() {
    Exec(
        "CREATE TABLE IF NOT EXISTS history_items ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "fingerprint TEXT NOT NULL UNIQUE,"
        "title TEXT NOT NULL DEFAULT '',"
        "preview TEXT NOT NULL DEFAULT '',"
        "application TEXT NOT NULL DEFAULT '',"
        "pin TEXT,"
        "pinned INTEGER NOT NULL DEFAULT 0,"
        "first_copied_at INTEGER NOT NULL,"
        "copied_at INTEGER NOT NULL,"
        "copy_count INTEGER NOT NULL DEFAULT 1,"
        "title_custom INTEGER NOT NULL DEFAULT 0,"
        "has_text INTEGER NOT NULL DEFAULT 0,"
        "has_image INTEGER NOT NULL DEFAULT 0,"
        "has_files INTEGER NOT NULL DEFAULT 0"
        ");"
    );
    Exec(
        "CREATE INDEX IF NOT EXISTS idx_history_items_copied_at "
        "ON history_items(copied_at DESC);"
    );
    Exec(
        "CREATE TABLE IF NOT EXISTS clipboard_formats ("
        "item_id INTEGER NOT NULL REFERENCES history_items(id) ON DELETE CASCADE,"
        "sequence INTEGER NOT NULL,"
        "format INTEGER NOT NULL,"
        "name TEXT NOT NULL,"
        "data BLOB NOT NULL,"
        "PRIMARY KEY(item_id, sequence)"
        ");"
    );
    Exec(
        "CREATE TABLE IF NOT EXISTS history_search_documents ("
        "item_id INTEGER PRIMARY KEY REFERENCES history_items(id) ON DELETE CASCADE,"
        "body TEXT NOT NULL DEFAULT '',"
        "paths TEXT NOT NULL DEFAULT ''"
        ");"
    );
    Exec(
        "CREATE VIRTUAL TABLE IF NOT EXISTS history_fts USING fts5("
        "body, paths, content='', contentless_delete=1, "
        "tokenize='trigram'"
        ");"
    );

    bool has_missing_documents = false;
    {
        Statement missing(
            m_db,
            "SELECT 1 FROM history_items AS items "
            "LEFT JOIN history_search_documents AS documents ON documents.item_id = items.id "
            "WHERE documents.item_id IS NULL LIMIT 1;"
        );
        const int result = sqlite3_step(missing.get());
        if (result == SQLITE_ROW) {
            has_missing_documents = true;
        } else if (result != SQLITE_DONE) {
            throw MakeSqliteError(m_db, "Unable to inspect search documents");
        }
    }
    if (has_missing_documents) {
        RebuildSearchDocuments();
    }
}

void Database::ReplaceFormats(
    sqlite3_int64 item_id,
    const std::vector<ClipboardFormatData> &data
) const {
    if (item_id <= 0) {
        throw std::runtime_error("Invalid clipboard item id");
    }
    if (data.size() > ClipboardRules::Limits::kMaximumFormats) {
        throw std::runtime_error("Too many clipboard formats");
    }

    std::uint64_t total_bytes = 0;
    for (const ClipboardFormatData &format : data) {
        if (format.name.size() > ClipboardRules::Limits::kMaximumFormatNameBytes / sizeof(wchar_t) ||
            format.bytes.size() > ClipboardRules::Limits::kMaximumPayloadBytes ||
            total_bytes > ClipboardRules::Limits::kMaximumPayloadBytes - format.bytes.size()) {
            throw std::runtime_error("Clipboard payload is too large");
        }
        total_bytes += format.bytes.size();
    }

    Statement remove(m_db, "DELETE FROM clipboard_formats WHERE item_id = ?1;");
    CheckSqliteResult(m_db, sqlite3_bind_int64(remove.get(), 1, item_id), "Unable to bind item id");
    if (sqlite3_step(remove.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to replace clipboard formats");
    }

    Statement insert(
        m_db,
        "INSERT INTO clipboard_formats(item_id, sequence, format, name, data) "
        "VALUES(?1, ?2, ?3, ?4, ?5);"
    );
    for (size_t index = 0; index < data.size(); ++index) {
        sqlite3_reset(insert.get());
        sqlite3_clear_bindings(insert.get());
        CheckSqliteResult(m_db, sqlite3_bind_int64(insert.get(), 1, item_id), "Unable to bind item id");
        CheckSqliteResult(
            m_db,
            sqlite3_bind_int64(insert.get(), 2, static_cast<sqlite3_int64>(index)),
            "Unable to bind clipboard format sequence"
        );
        CheckSqliteResult(
            m_db,
            sqlite3_bind_int64(insert.get(), 3, static_cast<sqlite3_int64>(data[index].format)),
            "Unable to bind clipboard format id"
        );
        BindText16(m_db, insert.get(), 4, data[index].name);
        BindBlob(m_db, insert.get(), 5, data[index].bytes);
        if (sqlite3_step(insert.get()) != SQLITE_DONE) {
            throw MakeSqliteError(m_db, "Unable to insert clipboard format");
        }
    }
}

void Database::ReplaceSearchIndex(
    sqlite3_int64 item_id,
    std::wstring_view body,
    std::wstring_view paths
) const {
    Statement remove_document(
        m_db,
        "DELETE FROM history_search_documents WHERE item_id = ?1;"
    );
    CheckSqliteResult(
        m_db,
        sqlite3_bind_int64(remove_document.get(), 1, item_id),
        "Unable to bind search document id"
    );
    if (sqlite3_step(remove_document.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to replace search document");
    }

    Statement insert_document(
        m_db,
        "INSERT INTO history_search_documents(item_id, body, paths) VALUES(?1, ?2, ?3);"
    );
    CheckSqliteResult(
        m_db,
        sqlite3_bind_int64(insert_document.get(), 1, item_id),
        "Unable to bind search document id"
    );
    BindText16(m_db, insert_document.get(), 2, body);
    BindText16(m_db, insert_document.get(), 3, paths);
    if (sqlite3_step(insert_document.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to insert search document");
    }

    Statement remove(m_db, "DELETE FROM history_fts WHERE rowid = ?1;");
    CheckSqliteResult(m_db, sqlite3_bind_int64(remove.get(), 1, item_id), "Unable to bind search item id");
    if (sqlite3_step(remove.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to replace clipboard search index");
    }
    if (body.empty() && paths.empty()) {
        return;
    }

    Statement insert(
        m_db,
        "INSERT INTO history_fts(rowid, body, paths) VALUES(?1, ?2, ?3);"
    );
    CheckSqliteResult(m_db, sqlite3_bind_int64(insert.get(), 1, item_id), "Unable to bind search item id");
    BindText16(m_db, insert.get(), 2, body);
    BindText16(m_db, insert.get(), 3, paths);
    if (sqlite3_step(insert.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to insert clipboard search index");
    }
}

std::vector<sqlite3_int64> Database::SearchIndexIds(
    std::wstring_view query,
    const SearchCancellation &is_cancelled
) const {
    if (!HasThreeCodePoints(query)) {
        return {};
    }

    Statement statement(
        m_db,
        "SELECT rowid FROM history_fts WHERE history_fts MATCH ?1;"
    );
    const std::wstring phrase = MakeFtsPhrase(query);
    BindText16(m_db, statement.get(), 1, phrase);
    std::vector<sqlite3_int64> ids;
    while (true) {
        if (is_cancelled && is_cancelled()) {
            return {};
        }
        const int result = sqlite3_step(statement.get());
        if (result == SQLITE_DONE) {
            break;
        }
        if (result != SQLITE_ROW) {
            throw MakeSqliteError(m_db, "Unable to search clipboard text");
        }
        ids.push_back(sqlite3_column_int64(statement.get(), 0));
    }
    return ids;
}

void Database::ForEachRawSearchDocument(
    const std::function<void(const SearchDocument &)> &callback,
    const SearchCancellation &is_cancelled
) const {
    Statement statement(
        m_db,
        "SELECT item_id, format, name, data FROM clipboard_formats "
        "WHERE format IN (1, 13, 15) "
        "OR name COLLATE NOCASE IN ("
        "'CF_TEXT', 'CF_UNICODETEXT', 'CF_HDROP', 'HTML Format', 'Rich Text Format'"
        ") ORDER BY item_id DESC, sequence ASC;"
    );

    bool has_item = false;
    sqlite3_int64 item_id = 0;
    std::vector<ClipboardFormatData> formats;
    const auto cancelled = [&]() {
        return is_cancelled && is_cancelled();
    };
    const auto emit = [&]() {
        if (!has_item) {
            return;
        }
        const ClipboardRules::SearchParts parts = ClipboardRules::SearchPartsFromFormats(formats);
        formats.clear();
        if (parts.body.empty() && parts.paths.empty()) {
            return;
        }
        callback(SearchDocument{
            item_id,
            std::move(parts.body),
            std::move(parts.paths)
        });
    };

    while (true) {
        if (cancelled()) {
            return;
        }
        const int result = sqlite3_step(statement.get());
        if (result == SQLITE_DONE) {
            if (!cancelled()) {
                emit();
            }
            break;
        }
        if (result != SQLITE_ROW) {
            throw MakeSqliteError(m_db, "Unable to load clipboard search text");
        }

        const sqlite3_int64 row_item_id = sqlite3_column_int64(statement.get(), 0);
        if (!has_item) {
            has_item = true;
            item_id = row_item_id;
        } else if (row_item_id != item_id) {
            emit();
            if (cancelled()) {
                return;
            }
            item_id = row_item_id;
        }

        ClipboardFormatData format;
        format.format = static_cast<UINT>(sqlite3_column_int64(statement.get(), 1));
        format.name = ColumnText16(statement.get(), 2);
        format.bytes = ColumnBlob(statement.get(), 3);
        formats.push_back(std::move(format));
    }
}

void Database::RebuildSearchDocuments() const {
    auto transaction = BeginTransaction();
    Exec("DELETE FROM history_search_documents;");

    Statement insert(
        m_db,
        "INSERT INTO history_search_documents(item_id, body, paths) VALUES(?1, ?2, ?3);"
    );
    ForEachRawSearchDocument([&](const SearchDocument &document) {
        sqlite3_reset(insert.get());
        sqlite3_clear_bindings(insert.get());
        CheckSqliteResult(
            m_db,
            sqlite3_bind_int64(insert.get(), 1, document.id),
            "Unable to bind search document id"
        );
        BindText16(m_db, insert.get(), 2, document.body);
        BindText16(m_db, insert.get(), 3, document.paths);
        if (sqlite3_step(insert.get()) != SQLITE_DONE) {
            throw MakeSqliteError(m_db, "Unable to rebuild search documents");
        }
    }, {});

    Exec(
        "INSERT OR IGNORE INTO history_search_documents(item_id, body, paths) "
        "SELECT id, '', '' FROM history_items;"
    );
    transaction.Commit();
}

void Database::ForEachSearchDocument(
    const std::function<void(const SearchDocument &)> &callback,
    const SearchCancellation &is_cancelled
) const {
    Statement statement(
        m_db,
        "SELECT item_id, substr(body, 1, 65536), substr(paths, 1, 65536) "
        "FROM history_search_documents ORDER BY item_id DESC;"
    );
    while (true) {
        if (is_cancelled && is_cancelled()) {
            return;
        }
        const int result = sqlite3_step(statement.get());
        if (result == SQLITE_DONE) {
            return;
        }
        if (result != SQLITE_ROW) {
            throw MakeSqliteError(m_db, "Unable to load clipboard search text");
        }
        SearchDocument document;
        document.id = sqlite3_column_int64(statement.get(), 0);
        document.body = ColumnText16(statement.get(), 1);
        document.paths = ColumnText16(statement.get(), 2);
        callback(document);
    }
}

void Database::Exec(const std::string_view sql) const {
    std::string sql_text(sql);
    char *error_message = nullptr;
    const int result = sqlite3_exec(m_db, sql_text.c_str(), nullptr, nullptr, &error_message);
    if (result != SQLITE_OK) {
        std::string message = "SQLite statement failed";
        if (error_message != nullptr) {
            message += ": ";
            message += error_message;
            sqlite3_free(error_message);
        } else {
            message += ": ";
            message += sqlite3_errmsg(m_db);
        }
        throw std::runtime_error(message);
    }
    if (error_message != nullptr) {
        sqlite3_free(error_message);
    }
}

std::optional<std::wstring> Database::GetSetting(std::wstring_view key) const {
    Statement statement(
        m_db,
        "SELECT value FROM app_state WHERE key = ?1 LIMIT 1;"
    );
    BindText16(m_db, statement.get(), 1, key);
    const int result = sqlite3_step(statement.get());
    if (result == SQLITE_DONE) {
        return std::nullopt;
    }
    if (result != SQLITE_ROW) {
        throw MakeSqliteError(m_db, "Unable to read setting");
    }
    return ColumnText16(statement.get(), 0);
}

void Database::SetSetting(std::wstring_view key, std::wstring_view value) const {
    Statement statement(
        m_db,
        "INSERT INTO app_state(key, value) VALUES(?1, ?2) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value;"
    );
    BindText16(m_db, statement.get(), 1, key);
    BindText16(m_db, statement.get(), 2, value);
    if (sqlite3_step(statement.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to write setting");
    }
}

const char *Database::ListTable(IgnoreListKind list) const {
    switch (list) {
    case IgnoreListKind::Applications:
        return "ignored_apps";
    case IgnoreListKind::Formats:
        return "ignored_formats";
    case IgnoreListKind::Regexps:
        return "ignored_regexps";
    }
    return "ignored_apps";
}

std::vector<std::wstring> Database::GetList(IgnoreListKind list) const {
    const std::string sql =
        std::string("SELECT value FROM ") + ListTable(list) + " ORDER BY rowid ASC;";
    Statement statement(m_db, sql.c_str());
    std::vector<std::wstring> values;
    while (true) {
        const int result = sqlite3_step(statement.get());
        if (result == SQLITE_DONE) {
            break;
        }
        if (result != SQLITE_ROW) {
            throw MakeSqliteError(m_db, "Unable to read settings list");
        }
        values.push_back(ColumnText16(statement.get(), 0));
    }
    return values;
}

void Database::ReplaceList(IgnoreListKind list, const std::vector<std::wstring> &values) const {
    const std::string delete_sql = "DELETE FROM " + std::string(ListTable(list)) + ";";
    const std::string insert_sql =
        "INSERT OR IGNORE INTO " + std::string(ListTable(list)) + "(value) VALUES(?1);";

    auto transaction = BeginTransaction();
    Exec(delete_sql);
    Statement statement(m_db, insert_sql.c_str());
    for (const std::wstring &value : values) {
        if (value.empty()) {
            continue;
        }
        sqlite3_reset(statement.get());
        sqlite3_clear_bindings(statement.get());
        BindText16(m_db, statement.get(), 1, value);
        if (sqlite3_step(statement.get()) != SQLITE_DONE) {
            throw MakeSqliteError(m_db, "Unable to write settings list");
        }
    }
    transaction.Commit();
}

void Database::ResetIgnoredFormats() const {
    ReplaceList(IgnoreListKind::Formats, ClipboardRules::DefaultIgnoredFormats());
}

void Database::SaveClipboard(const ClipboardSnapshot &capture, int max_unpinned) const {
    if (capture.fingerprint.empty() || capture.data.empty()) {
        return;
    }

    const int bounded_size = std::clamp(max_unpinned, 1, 999);
    const std::wstring stored_preview = ClipboardRules::StoredPreview(capture.preview);
    const ClipboardRules::SearchParts search = ClipboardRules::SearchPartsFromFormats(capture.data);
    const sqlite3_int64 now = CurrentUnixMilliseconds();
    sqlite3_int64 item_id = 0;
    {
        auto transaction = BeginTransaction();
        Statement find(m_db, "SELECT id FROM history_items WHERE fingerprint = ?1 LIMIT 1;");
        BindText16(m_db, find.get(), 1, capture.fingerprint);
        const int result = sqlite3_step(find.get());
        const bool existing = result == SQLITE_ROW;
        if (result != SQLITE_ROW && result != SQLITE_DONE) {
            throw MakeSqliteError(m_db, "Unable to find clipboard history");
        }
        if (existing) {
            item_id = sqlite3_column_int64(find.get(), 0);
            Statement update(
                m_db,
                "UPDATE history_items SET "
                "title = CASE WHEN title_custom = 0 THEN ?1 ELSE title END, "
                "preview = ?2, application = ?3, copied_at = ?4, "
                "copy_count = copy_count + 1, has_text = ?5, has_image = ?6, has_files = ?7 "
                "WHERE id = ?8;"
            );
            BindText16(m_db, update.get(), 1, capture.title);
            BindText16(m_db, update.get(), 2, stored_preview);
            BindText16(m_db, update.get(), 3, capture.application);
            CheckSqliteResult(m_db, sqlite3_bind_int64(update.get(), 4, now), "Unable to bind copy time");
            CheckSqliteResult(m_db, sqlite3_bind_int(update.get(), 5, capture.has_text ? 1 : 0), "Unable to bind text flag");
            CheckSqliteResult(m_db, sqlite3_bind_int(update.get(), 6, capture.has_image ? 1 : 0), "Unable to bind image flag");
            CheckSqliteResult(m_db, sqlite3_bind_int(update.get(), 7, capture.has_files ? 1 : 0), "Unable to bind file flag");
            CheckSqliteResult(m_db, sqlite3_bind_int64(update.get(), 8, item_id), "Unable to bind item id");
            if (sqlite3_step(update.get()) != SQLITE_DONE) {
                throw MakeSqliteError(m_db, "Unable to update clipboard history");
            }
        } else {
            Statement insert(
                m_db,
                "INSERT INTO history_items("
                "fingerprint, title, preview, application, first_copied_at, copied_at, "
                "copy_count, has_text, has_image, has_files"
                ") VALUES(?1, ?2, ?3, ?4, ?5, ?5, 1, ?6, ?7, ?8);"
            );
            BindText16(m_db, insert.get(), 1, capture.fingerprint);
            BindText16(m_db, insert.get(), 2, capture.title);
            BindText16(m_db, insert.get(), 3, stored_preview);
            BindText16(m_db, insert.get(), 4, capture.application);
            CheckSqliteResult(m_db, sqlite3_bind_int64(insert.get(), 5, now), "Unable to bind copy time");
            CheckSqliteResult(m_db, sqlite3_bind_int(insert.get(), 6, capture.has_text ? 1 : 0), "Unable to bind text flag");
            CheckSqliteResult(m_db, sqlite3_bind_int(insert.get(), 7, capture.has_image ? 1 : 0), "Unable to bind image flag");
            CheckSqliteResult(m_db, sqlite3_bind_int(insert.get(), 8, capture.has_files ? 1 : 0), "Unable to bind file flag");
            if (sqlite3_step(insert.get()) != SQLITE_DONE) {
                throw MakeSqliteError(m_db, "Unable to insert clipboard history");
            }
            item_id = sqlite3_last_insert_rowid(m_db);
        }

        ReplaceFormats(item_id, capture.data);
        ReplaceSearchIndex(item_id, search.body, search.paths);
        transaction.Commit();
    }
    TrimUnpinned(bounded_size);
}

void Database::TrimUnpinned(int max_unpinned) const {
    const int bounded_size = std::clamp(max_unpinned, 1, 999);
    std::vector<sqlite3_int64> removed_ids;
    {
        Statement select(
            m_db,
            "SELECT id FROM history_items WHERE pinned = 0 AND id NOT IN ("
            "SELECT id FROM history_items WHERE pinned = 0 "
            "ORDER BY copied_at DESC, id DESC LIMIT ?1);"
        );
        CheckSqliteResult(m_db, sqlite3_bind_int(select.get(), 1, bounded_size), "Unable to bind history size");
        while (true) {
            const int result = sqlite3_step(select.get());
            if (result == SQLITE_DONE) {
                break;
            }
            if (result != SQLITE_ROW) {
                throw MakeSqliteError(m_db, "Unable to find expired clipboard history");
            }
            removed_ids.push_back(sqlite3_column_int64(select.get(), 0));
        }
    }
    if (removed_ids.empty()) {
        return;
    }

    auto transaction = BeginTransaction();
    Statement remove_index(
        m_db,
        "DELETE FROM history_fts WHERE rowid IN ("
        "SELECT id FROM history_items WHERE pinned = 0 AND id NOT IN ("
        "SELECT id FROM history_items WHERE pinned = 0 "
        "ORDER BY copied_at DESC, id DESC LIMIT ?1));"
    );
    CheckSqliteResult(m_db, sqlite3_bind_int(remove_index.get(), 1, bounded_size), "Unable to bind history size");
    if (sqlite3_step(remove_index.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to trim clipboard search index");
    }
    Statement trim(
        m_db,
        "DELETE FROM history_items WHERE pinned = 0 AND id NOT IN ("
        "SELECT id FROM history_items WHERE pinned = 0 "
        "ORDER BY copied_at DESC, id DESC LIMIT ?1);"
    );
    CheckSqliteResult(m_db, sqlite3_bind_int(trim.get(), 1, bounded_size), "Unable to bind history size");
    if (sqlite3_step(trim.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to trim clipboard history");
    }
    transaction.Commit();
}

std::optional<Database::MetadataVersion> Database::ReadMetadataVersion() const {
    if (!sqlite3_get_autocommit(m_db)) {
        return std::nullopt;
    }
    Statement version(m_db, "PRAGMA main.data_version;");
    if (sqlite3_step(version.get()) != SQLITE_ROW) {
        throw MakeSqliteError(m_db, "Unable to read clipboard history version");
    }
    const char *locale = std::setlocale(LC_CTYPE, nullptr);
    if (!locale) {
        return std::nullopt;
    }
    return MetadataVersion{
        sqlite3_total_changes64(m_db), sqlite3_column_int64(version.get(), 0), locale
    };
}

std::vector<ClipboardItem> Database::SearchHistory(
    std::wstring_view query,
    int search_mode,
    int sort_by,
    bool pins_at_bottom,
    SearchCancellation is_cancelled,
    std::optional<std::wstring_view> display_image_placeholder
) const {
    const auto cancelled = [&]() {
        return is_cancelled && is_cancelled();
    };
    if (cancelled()) {
        return {};
    }

    const bool use_fts = HasThreeCodePoints(query);
    const auto version = search_mode == 0 && !query.empty() ? ReadMetadataVersion() : std::nullopt;
    const char *locale = query.empty() || search_mode == 2 ? nullptr : std::setlocale(LC_CTYPE, nullptr);
    const bool c_locale = locale && std::strcmp(locale, "C") == 0;
    const auto lower = [c_locale](wchar_t character) -> wchar_t {
        if (c_locale && character <= 0x7f) {
            return character >= L'A' && character <= L'Z' ? character + (L'a' - L'A') : character;
        }
        return static_cast<wchar_t>(::towlower(character));
    };
    std::wstring lower_query;
    if (search_mode != 2) {
        lower_query.resize(query.size());
        std::transform(query.begin(), query.end(), lower_query.begin(), lower);
    }
    const auto trigram_at = [](std::wstring_view text, size_t i) {
        return TrigramHash(text[i - 2], text[i - 1], text[i], kMetadataTrigramBits);
    };
    const bool build_filter = version && version != m_metadataVersion;
    if (build_filter) {
        m_metadataVersion.reset();
        m_metadataTrigrams.reset();
    }
    bool skip_metadata = false;
    if (use_fts && version && version == m_metadataVersion) {
        for (size_t i = 2; i < lower_query.size(); ++i) {
            if (!m_metadataTrigrams.test(trigram_at(lower_query, i))) {
                skip_metadata = true;
                break;
            }
        }
    }

    // Empty display queries can skip preview materialization inside SQLite.
    const bool omit_display_preview = query.empty() && display_image_placeholder.has_value();
    const auto select_metadata = [](bool omit_preview) {
        std::string sql = "SELECT id, title, ";
        sql += omit_preview
            ? "CASE WHEN title <> '' AND title <> ?2 THEN NULL ELSE substr(preview, 1, 4096) END"
            : "substr(preview, 1, 4096)";
        sql += ", application, COALESCE(pin, ''), pinned, "
            "first_copied_at, copied_at, copy_count, has_text, has_image, has_files "
            "FROM history_items";
        return sql;
    };

    const auto needs_preview = [&](const ClipboardItem &item) {
        return !display_image_placeholder || item.title.empty() || item.title == *display_image_placeholder;
    };
    const auto sortAndLoad = [&](std::vector<ClipboardItem> &items, bool fuzzyResults) {
        std::stable_sort(items.begin(), items.end(), [sort_by, pins_at_bottom, fuzzyResults](const auto &lhs, const auto &rhs) {
            if (lhs.pinned != rhs.pinned) {
                return pins_at_bottom ? !lhs.pinned && rhs.pinned : lhs.pinned && !rhs.pinned;
            }
            if (fuzzyResults) return false; // stable_sort preserves relevance within each section.
            if (sort_by == 1 && lhs.first_copied_at != rhs.first_copied_at) {
                return lhs.first_copied_at > rhs.first_copied_at;
            }
            if (sort_by == 2 && lhs.copy_count != rhs.copy_count) {
                return lhs.copy_count > rhs.copy_count;
            }
            if (lhs.copied_at != rhs.copied_at) {
                return lhs.copied_at > rhs.copied_at;
            }
            return lhs.id > rhs.id;
        });
        for (auto &item : items) {
            if (cancelled()) return false;
            LoadPayload(item, PayloadMode::Metadata);
        }
        return true;
    };
    if (skip_metadata) {
        const auto ids = SearchIndexIds(query, is_cancelled);
        std::vector<ClipboardItem> matches;
        matches.reserve(ids.size());
        if (!ids.empty()) {
            const auto by_id = select_metadata(display_image_placeholder.has_value()) + " WHERE id = ?1;";
            Statement statement(m_db, by_id.c_str());
            if (display_image_placeholder) {
                BindText16(m_db, statement.get(), 2, *display_image_placeholder);
            }
            for (const auto id : ids) {
                if (cancelled()) return {};
                CheckSqliteResult(m_db, sqlite3_bind_int64(statement.get(), 1, id), "Unable to bind item id");
                const int result = sqlite3_step(statement.get());
                if (result == SQLITE_ROW) {
                    matches.push_back(ReadItemMetadata(statement.get()));
                } else if (result != SQLITE_DONE) {
                    throw MakeSqliteError(m_db, "Unable to query clipboard history");
                }
                sqlite3_reset(statement.get());
            }
        }
        if (cancelled()) return {};
        // A concurrent commit between the version check and the indexed reads requires a full scan.
        if (version == ReadMetadataVersion()) {
            if (!sortAndLoad(matches, false)) return {};
            return matches;
        }
    }

    std::vector<ClipboardItem> all;
    {
        const auto sql = select_metadata(omit_display_preview) + " ORDER BY id DESC;";
        Statement statement(m_db, sql.c_str());
        if (omit_display_preview) {
            BindText16(m_db, statement.get(), 2, *display_image_placeholder);
        }
        while (true) {
            if (cancelled()) return {};
            const int result = sqlite3_step(statement.get());
            if (result == SQLITE_DONE) break;
            if (result != SQLITE_ROW) {
                throw MakeSqliteError(m_db, "Unable to query clipboard history");
            }
            all.push_back(ReadItemMetadata(statement.get()));
        }
    }
    if (query.empty()) {
        if (cancelled() || !sortAndLoad(all, false)) {
            return {};
        }
        return all;
    }

    bool fuzzyResults = false;

    const auto itemIndexForId = [&all](sqlite3_int64 id) -> std::optional<size_t> {
        const auto found = std::lower_bound(
            all.begin(),
            all.end(),
            id,
            [](const ClipboardItem &item, sqlite3_int64 value) {
                return item.id > value;
            }
        );
        if (found == all.end() || found->id != id) {
            return std::nullopt;
        }
        return static_cast<size_t>(found - all.begin());
    };

    const auto considerFuzzyScore = [&lower_query](std::optional<double> &best, std::wstring_view text) {
        if (const auto score = FuzzyScore(text, lower_query)) {
            if (!best || *score < *best) {
                best = *score;
            }
        }
    };

    std::vector<size_t> selected;
    if (search_mode != 0) {
        selected.reserve(all.size());
    }
    const auto selectExact = [&]() {
        std::wstring lower_text;
        const auto containsExact = [&](std::wstring_view text, bool collect = false) {
            if (!collect && text.size() < lower_query.size()) {
                return false;
            }
            lower_text.resize(text.size());
            for (size_t i = 0; i < text.size(); ++i) {
                lower_text[i] = lower(text[i]);
                // Consecutive trigrams are equal only in a run of the same character.
                if (collect && i >= 2 && (i == 2 || lower_text[i] != lower_text[i - 1] ||
                    lower_text[i] != lower_text[i - 2] || lower_text[i] != lower_text[i - 3])) {
                    m_metadataTrigrams.set(trigram_at(lower_text, i));
                }
            }
            return lower_text.find(lower_query) != std::wstring::npos;
        };
        std::unordered_set<sqlite3_int64> indexed_ids;
        std::vector<unsigned char> document_matches;
        if (use_fts) {
            for (const sqlite3_int64 id : SearchIndexIds(query, is_cancelled)) {
                if (cancelled()) {
                    return;
                }
                indexed_ids.insert(id);
            }
        } else {
            document_matches.resize(all.size());
            ForEachSearchDocument([&](const SearchDocument &document) {
                const auto index = itemIndexForId(document.id);
                if (index.has_value()) {
                    document_matches[*index] = containsExact(document.body) ||
                        containsExact(document.paths);
                }
            }, is_cancelled);
            if (cancelled()) {
                return;
            }
        }
        size_t retained = 0;
        for (size_t index = 0; index < all.size(); ++index) {
            if (cancelled()) {
                return;
            }
            ClipboardItem &item = all[index];
            const bool title_matches = containsExact(item.title, build_filter);
            const bool preview_matches = (build_filter || !title_matches) &&
                containsExact(item.preview, build_filter);
            const bool matches_payload = use_fts
                ? indexed_ids.contains(item.id)
                : document_matches[index] != 0;
            const bool matches = title_matches || preview_matches || matches_payload;
            if (search_mode == 0) {
                if (!matches || !needs_preview(item)) {
                    std::wstring{}.swap(item.preview);
                }
                if (matches) {
                    if (retained != index) {
                        all[retained] = std::move(item);
                    }
                    ++retained;
                }
            } else if (matches) {
                selected.push_back(index);
            }
        }
        if (search_mode == 0) {
            all.resize(retained);
        }
    };
    const auto selectRegex = [&]() {
        std::wregex regex;
        try {
            regex.assign(query.begin(), query.end());
        } catch (const std::regex_error&) {
            return;
        }
        const auto matchesRegex = [&regex](std::wstring_view text) {
            return ClipboardRules::RegexSearchBounded(regex, text);
        };
        std::vector<unsigned char> document_matches(all.size(), 0);
        ForEachSearchDocument([&](const SearchDocument &document) {
            const auto index = itemIndexForId(document.id);
            if (index.has_value()) {
                document_matches[*index] = matchesRegex(document.body) ||
                    matchesRegex(document.paths);
            }
        }, is_cancelled);
        if (cancelled()) {
            return;
        }
        for (size_t index = 0; index < all.size(); ++index) {
            if (cancelled()) {
                return;
            }
            const ClipboardItem &item = all[index];
            if (matchesRegex(item.title) || matchesRegex(item.preview) ||
                document_matches[index] != 0) {
                selected.push_back(index);
            }
        }
    };
    const auto selectFuzzy = [&]() {
        fuzzyResults = true;
        std::vector<std::optional<double>> best_scores(all.size());
        for (size_t index = 0; index < all.size(); ++index) {
            if (cancelled()) {
                return;
            }
            considerFuzzyScore(best_scores[index], all[index].title);
            considerFuzzyScore(best_scores[index], all[index].preview);
        }
        ForEachSearchDocument([&](const SearchDocument &document) {
            const auto index = itemIndexForId(document.id);
            if (!index.has_value()) {
                return;
            }
            considerFuzzyScore(best_scores[*index], document.body);
            considerFuzzyScore(best_scores[*index], document.paths);
        }, is_cancelled);
        if (cancelled()) {
            return;
        }

        std::vector<std::pair<double, size_t>> fuzzy;
        fuzzy.reserve(all.size());
        for (size_t index = 0; index < all.size(); ++index) {
            if (cancelled()) {
                return;
            }
            if (best_scores[index].has_value()) {
                fuzzy.emplace_back(*best_scores[index], index);
            }
        }
        std::stable_sort(fuzzy.begin(), fuzzy.end(), [](const auto &lhs, const auto &rhs) {
            return lhs.first < rhs.first;
        });
        for (const auto &[score, index] : fuzzy) {
            selected.push_back(index);
        }
    };

    if (search_mode == 0) {
        selectExact();
        if (cancelled() || !sortAndLoad(all, false)) {
            return {};
        }
        if (build_filter && version == ReadMetadataVersion() && !cancelled()) {
            m_metadataVersion = version;
        }
        return all;
    } else if (search_mode == 1) {
        selectFuzzy();
    } else if (search_mode == 2) {
        selectRegex();
    } else {
        selectExact();
        if (!cancelled() && selected.empty()) {
            selectRegex();
        }
        if (!cancelled() && selected.empty()) {
            selectFuzzy();
        }
    }

    std::vector<ClipboardItem> filtered;
    filtered.reserve(selected.size());
    for (const size_t index : selected) {
        if (cancelled()) {
            return {};
        }
        auto &item = all[index];
        if (!needs_preview(item)) {
            std::wstring{}.swap(item.preview);
        }
        filtered.push_back(std::move(item));
    }

    if (cancelled() || !sortAndLoad(filtered, fuzzyResults)) {
        return {};
    }
    return filtered;
}

std::optional<ClipboardItem> Database::GetItem(sqlite3_int64 id, PayloadMode payload_mode) const {
    Statement statement(
        m_db,
        "SELECT id, title, preview, application, COALESCE(pin, ''), pinned, "
        "first_copied_at, copied_at, copy_count, has_text, has_image, has_files "
        "FROM history_items WHERE id = ?1 LIMIT 1;",
        &m_getItemStatement
    );
    CheckSqliteResult(m_db, sqlite3_bind_int64(statement.get(), 1, id), "Unable to bind item id");
    const int result = sqlite3_step(statement.get());
    if (result == SQLITE_DONE) {
        return std::nullopt;
    }
    if (result != SQLITE_ROW) {
        throw MakeSqliteError(m_db, "Unable to read clipboard item");
    }

    ClipboardItem item = ReadItemMetadata(statement.get());
    LoadPayload(item, payload_mode);
    return item;
}

std::vector<ClipboardItem> Database::GetPinnedItems(PayloadMode payload_mode) const {
    std::vector<ClipboardItem> pinned;
    Statement statement(
        m_db,
        "SELECT id, title, preview, application, COALESCE(pin, ''), pinned, "
        "first_copied_at, copied_at, copy_count, has_text, has_image, has_files "
        "FROM history_items WHERE pinned = 1 ORDER BY id DESC;"
    );
    while (true) {
        const int result = sqlite3_step(statement.get());
        if (result == SQLITE_DONE) {
            break;
        }
        if (result != SQLITE_ROW) {
            throw MakeSqliteError(m_db, "Unable to read pinned clipboard items");
        }
        ClipboardItem item = ReadItemMetadata(statement.get());
        LoadPayload(item, payload_mode);
        pinned.push_back(std::move(item));
    }
    return pinned;
}

void Database::LoadPayload(ClipboardItem &item, PayloadMode payload_mode) const {
    if (payload_mode == PayloadMode::Metadata && !item.has_files) {
        return;
    }

    const char *sql = nullptr;
    sqlite3_stmt **cache = nullptr;
    if (payload_mode == PayloadMode::Full) {
        sql =
            "SELECT format, name, data FROM clipboard_formats "
            "WHERE item_id = ?1 ORDER BY sequence ASC;";
    } else if (item.has_files) {
        sql =
            "SELECT format, name, data FROM clipboard_formats "
            "WHERE item_id = ?1 AND (format = 15 OR name COLLATE NOCASE = 'CF_HDROP') "
            "ORDER BY sequence ASC LIMIT 1;";
    } else if (item.has_image) {
        cache = &m_imagePreviewStatement;
        // Keep image BLOBs out of the format-priority sort.
        sql =
            "SELECT format, name, data FROM clipboard_formats "
            "WHERE rowid = (SELECT rowid FROM clipboard_formats WHERE item_id = ?1 AND ("
            "format IN (8, 17) OR name COLLATE NOCASE IN ("
            "'PNG', 'image/png', 'JFIF', 'image/jpeg', 'TIFF', 'image/tiff', "
            "'HEIC', 'image/heic')) "
            "ORDER BY CASE "
            "WHEN name COLLATE NOCASE IN ('PNG', 'image/png', 'JFIF', 'image/jpeg', "
            "'TIFF', 'image/tiff', 'HEIC', 'image/heic') THEN 0 "
            "WHEN format = 17 THEN 1 "
            "WHEN format = 8 THEN 2 ELSE 3 END, sequence ASC LIMIT 1);";
    } else if (item.has_text) {
        sql =
            "SELECT format, name, data FROM clipboard_formats "
            "WHERE item_id = ?1 AND (format IN (1, 13) OR name COLLATE NOCASE IN ("
            "'CF_TEXT', 'CF_UNICODETEXT')) "
            "ORDER BY CASE WHEN format = 13 OR name COLLATE NOCASE = 'CF_UNICODETEXT' "
            "THEN 0 ELSE 1 END, sequence ASC LIMIT 1;";
    } else {
        return;
    }

    Statement statement(m_db, sql, cache);
    CheckSqliteResult(m_db, sqlite3_bind_int64(statement.get(), 1, item.id), "Unable to bind item id");
    while (true) {
        const int result = sqlite3_step(statement.get());
        if (result == SQLITE_DONE) {
            break;
        }
        if (result != SQLITE_ROW) {
            throw MakeSqliteError(m_db, "Unable to load clipboard formats");
        }

        ClipboardFormatData format;
        format.format = static_cast<UINT>(sqlite3_column_int64(statement.get(), 0));
        format.name = ColumnText16(statement.get(), 1);
        format.bytes = ColumnBlob(statement.get(), 2);
        if (ClipboardRules::IsFilesFormat(format)) {
            item.file_paths = ClipboardRules::DecodeDropPaths(format.bytes);
        }
        if (payload_mode != PayloadMode::Metadata) {
            item.data.push_back(std::move(format));
        }
    }
}

void Database::DeleteItem(sqlite3_int64 id) const {
    auto transaction = BeginTransaction();
    Statement remove_index(m_db, "DELETE FROM history_fts WHERE rowid = ?1;");
    CheckSqliteResult(m_db, sqlite3_bind_int64(remove_index.get(), 1, id), "Unable to bind search item id");
    if (sqlite3_step(remove_index.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to delete clipboard search index");
    }

    Statement statement(m_db, "DELETE FROM history_items WHERE id = ?1;");
    CheckSqliteResult(m_db, sqlite3_bind_int64(statement.get(), 1, id), "Unable to bind item id");
    if (sqlite3_step(statement.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to delete history item");
    }
    transaction.Commit();
}

void Database::DeleteUnpinned() const {
    auto transaction = BeginTransaction();
    Exec("DELETE FROM history_fts WHERE rowid IN (SELECT id FROM history_items WHERE pinned = 0);");
    Exec("DELETE FROM history_items WHERE pinned = 0;");
    transaction.Commit();
}

void Database::DeleteAll() const {
    auto transaction = BeginTransaction();
    Exec("DELETE FROM history_fts;");
    Exec("DELETE FROM history_items;");
    transaction.Commit();
}

void Database::TogglePin(sqlite3_int64 id, std::wstring_view pin_key, bool pinned) const {
    Statement statement(
        m_db,
        "UPDATE history_items SET pinned = ?1, pin = ?2 WHERE id = ?3;"
    );
    CheckSqliteResult(m_db, sqlite3_bind_int(statement.get(), 1, pinned ? 1 : 0), "Unable to bind pin flag");
    if (pinned) {
        BindText16(m_db, statement.get(), 2, pin_key);
    } else {
        CheckSqliteResult(m_db, sqlite3_bind_null(statement.get(), 2), "Unable to clear pin key");
    }
    CheckSqliteResult(m_db, sqlite3_bind_int64(statement.get(), 3, id), "Unable to bind item id");
    if (sqlite3_step(statement.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to update pin");
    }
}

void Database::UpdatePinnedItem(
    sqlite3_int64 id,
    std::wstring_view pin_key,
    std::wstring_view title,
    std::wstring_view text
) const {
    const std::wstring preview = ClipboardRules::StoredPreview(
        ClipboardRules::MakeTitle(std::wstring(text), true)
    );
    ClipboardFormatData data;
    data.name = L"CF_UNICODETEXT";
    data.format = CF_UNICODETEXT;
    data.bytes.resize((text.size() + 1) * sizeof(wchar_t));
    std::memcpy(data.bytes.data(), text.data(), text.size() * sizeof(wchar_t));
    std::memset(data.bytes.data() + text.size() * sizeof(wchar_t), 0, sizeof(wchar_t));

    {
        auto transaction = BeginTransaction();
        Statement update(
            m_db,
            "UPDATE history_items SET pin = ?1, pinned = 1, title = ?2, preview = ?3, "
            "title_custom = 1, has_text = 1, has_image = 0, has_files = 0 "
            "WHERE id = ?4;"
        );
        BindText16(m_db, update.get(), 1, pin_key);
        BindText16(m_db, update.get(), 2, title.empty() ? preview : title);
        BindText16(m_db, update.get(), 3, preview);
        CheckSqliteResult(m_db, sqlite3_bind_int64(update.get(), 4, id), "Unable to bind item id");
        if (sqlite3_step(update.get()) != SQLITE_DONE) {
            throw MakeSqliteError(m_db, "Unable to update pinned item");
        }
        ReplaceFormats(id, {data});
        ReplaceSearchIndex(id, text, {});
        transaction.Commit();
    }
}

void Database::UpdatePinnedMetadata(
    sqlite3_int64 id,
    std::wstring_view pin_key,
    std::wstring_view title
) const {
    Statement update(
        m_db,
        "UPDATE history_items SET pin = ?1, pinned = 1, title = ?2, title_custom = 1 "
        "WHERE id = ?3;"
    );
    BindText16(m_db, update.get(), 1, pin_key);
    BindText16(m_db, update.get(), 2, title);
    CheckSqliteResult(m_db, sqlite3_bind_int64(update.get(), 3, id), "Unable to bind item id");
    if (sqlite3_step(update.get()) != SQLITE_DONE) {
        throw MakeSqliteError(m_db, "Unable to update pinned metadata");
    }
}

void Database::RegenerateTitles(bool show_special_symbols) const {
    auto transaction = BeginTransaction();
    Statement select(m_db, "SELECT id, preview FROM history_items WHERE title_custom = 0;");
    std::vector<std::pair<sqlite3_int64, std::wstring>> values;
    while (true) {
        const int result = sqlite3_step(select.get());
        if (result == SQLITE_DONE) {
            break;
        }
        if (result != SQLITE_ROW) {
            throw MakeSqliteError(m_db, "Unable to read history titles");
        }
        values.emplace_back(
            sqlite3_column_int64(select.get(), 0),
            ClipboardRules::MakeTitle(ColumnText16(select.get(), 1), show_special_symbols)
        );
    }

    Statement update(m_db, "UPDATE history_items SET title = ?1 WHERE id = ?2;");
    for (const auto &[id, title] : values) {
        sqlite3_reset(update.get());
        sqlite3_clear_bindings(update.get());
        BindText16(m_db, update.get(), 1, title);
        CheckSqliteResult(m_db, sqlite3_bind_int64(update.get(), 2, id), "Unable to bind item id");
        if (sqlite3_step(update.get()) != SQLITE_DONE) {
            throw MakeSqliteError(m_db, "Unable to regenerate history title");
        }
    }
    transaction.Commit();
}

sqlite3_int64 Database::CountRows(const char *table) const {
    const std::string sql = "SELECT COUNT(*) FROM " + std::string(table) + ";";
    Statement statement(m_db, sql.c_str());
    if (sqlite3_step(statement.get()) != SQLITE_ROW) {
        throw MakeSqliteError(m_db, "Unable to count SQLite rows");
    }
    return sqlite3_column_int64(statement.get(), 0);
}

sqlite3_int64 Database::CountItems() const {
    return CountRows("history_items");
}

std::uintmax_t Database::StorageBytes() const {
    std::uintmax_t total = 0;
    const std::filesystem::path paths[] = {m_path, m_path.wstring() + L"-wal", m_path.wstring() + L"-shm"};
    for (const auto &path : paths) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) {
            total += std::filesystem::file_size(path, error);
        }
    }
    return total;
}

void Database::MarkCopied(sqlite3_int64 id) const {
    Statement statement(m_db, "UPDATE history_items SET copied_at = ?1, copy_count = copy_count + 1 WHERE id = ?2;");
    CheckSqliteResult(m_db, sqlite3_bind_int64(statement.get(), 1, CurrentUnixMilliseconds()), "Unable to bind copy time");
    CheckSqliteResult(m_db, sqlite3_bind_int64(statement.get(), 2, id), "Unable to bind item id");
    if (sqlite3_step(statement.get()) != SQLITE_DONE) throw MakeSqliteError(m_db, "Unable to update copy count");
}
