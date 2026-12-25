#include "UpdateChecker.h"

#include "Localization.h"

int main() {
    if (!IsNewerSemanticVersion(L"1.0.0", L"1.0.1")) return 1;
    if (!IsNewerSemanticVersion(L"1.0.9", L"v1.0.10")) return 2;
    if (!IsNewerSemanticVersion(L"1.9.9", L"2.0.0")) return 3;
    if (IsNewerSemanticVersion(L"1.0.1", L"1.0.1")) return 4;
    if (IsNewerSemanticVersion(L"1.0.2", L"1.0.1")) return 5;
    if (IsNewerSemanticVersion(L"1.0", L"1.0.1")) return 6;
    if (IsNewerSemanticVersion(L"1.0.0", L"release-1.0.1")) return 7;
    if (IsNewerSemanticVersion(L"1.0.0", L"2147483648.0.0")) return 8;

    constexpr auto mode = UpdateCheckMode::Automatic;
    const auto newer = EvaluateUpdateResponse(mode, 200,
        R"({"tag_name":"V2147483647.0.0","html_url":"https://github.com/halifox/maccy_for_windows/releases/tag/test"})");
    if (!newer.succeeded || !newer.update_available || newer.mode != mode ||
        newer.latest_version != L"2147483647.0.0" ||
        newer.release_url != L"https://github.com/halifox/maccy_for_windows/releases/tag/test") return 9;

    const auto older = EvaluateUpdateResponse(mode, 200,
        R"({"tag_name":"0.0.0","html_url":"https://example.org/releases/tag/test"})");
    if (!older.succeeded || older.update_available ||
        older.release_url != L"https://github.com/halifox/maccy_for_windows/releases/latest") return 10;

    if (EvaluateUpdateResponse(mode, 200, "{").error !=
        Localization::Text(IDS_UPDATE_INVALID_JSON)) return 11;
    if (EvaluateUpdateResponse(mode, 200, "[]").error !=
        Localization::Text(IDS_UPDATE_INVALID_RELEASE)) return 12;
    if (EvaluateUpdateResponse(mode, 200, R"({"tag_name":12})").error !=
        Localization::Text(IDS_UPDATE_RELEASE_TAG_MISSING)) return 13;
    if (EvaluateUpdateResponse(mode, 200, R"({"tag_name":"1.2.3-rc"})").error !=
        Localization::Text(IDS_UPDATE_RELEASE_VERSION_INVALID)) return 14;
    if (EvaluateUpdateResponse(mode, 403, R"({"message":"限流"})").error !=
        Localization::Format(IDS_UPDATE_HTTP_ERROR, {L"403", L"限流"})) return 15;
    if (EvaluateUpdateResponse(mode, 302, R"({"message":null})").error !=
        Localization::Format(IDS_UPDATE_HTTP_STATUS, {L"302"})) return 16;
    if (EvaluateUpdateResponse(mode, 200, "{\"tag_name\":\"\xFF\"}").error !=
        Localization::Text(IDS_UPDATE_INVALID_JSON)) return 17;

    if (Localization::FromUtf8("中文\xF0\x9F\x98\x80") != L"中文\U0001F600") return 18;
    const std::wstring embedded_null{L'a', L'\0', L'b'};
    if (Localization::FromUtf8(std::string_view("a\0b", 3)) != embedded_null) return 19;
    return 0;
}
