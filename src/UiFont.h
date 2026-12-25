#pragma once

#include "PlatformConfig.h"

#include <atlbase.h>
#include <atlapp.h>
#include <atlgdi.h>

namespace UiFont {

constexpr int kBodyPointSize = 9;
constexpr int kSmallPointSize = 7;

inline UINT DpiForWindow(HWND window) {
    if (window != nullptr) {
        const UINT dpi = ::GetDpiForWindow(window);
        if (dpi > 0) {
            return dpi;
        }
    }
    return USER_DEFAULT_SCREEN_DPI;
}

namespace detail {

inline const LOGFONTW& MessageFont() {
    static const LOGFONTW font = [] {
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        if (::SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, metrics.cbSize, &metrics, 0)) {
            return metrics.lfMessageFont;
        }
        LOGFONTW fallback{};
        fallback.lfCharSet = DEFAULT_CHARSET;
        return fallback;
    }();
    return font;
}

struct FaceMatch {
    const wchar_t* name;
    bool found = false;
};

inline int CALLBACK MatchFace(const LOGFONTW* font, const TEXTMETRICW*, DWORD, LPARAM data) {
    auto& match = *reinterpret_cast<FaceMatch*>(data);
    // Creation alone cannot distinguish an installed face from a GDI substitute.
    match.found = _wcsicmp(font->lfFaceName, match.name) == 0;
    return !match.found;
}

inline bool HasFace(HDC dc, const wchar_t* face) {
    LOGFONTW requested{};
    requested.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(requested.lfFaceName, face);
    FaceMatch match{face};
    ::EnumFontFamiliesExW(dc, &requested, MatchFace, reinterpret_cast<LPARAM>(&match), 0);
    return match.found;
}

inline const wchar_t* FirstInstalledFace(const wchar_t* const* faces, size_t count) {
    CClientDC dc(nullptr);
    if (dc.m_hDC != nullptr) {
        for (size_t i = 0; i < count; ++i) {
            if (HasFace(dc, faces[i])) {
                return faces[i];
            }
        }
    }
    return MessageFont().lfFaceName;
}

} // namespace detail

inline const wchar_t* SelectFace(LANGID language) {
    switch (PRIMARYLANGID(language)) {
    case LANG_CHINESE:
        switch (SUBLANGID(language)) {
        case SUBLANG_CHINESE_SIMPLIFIED:
        case SUBLANG_CHINESE_SINGAPORE: {
            constexpr const wchar_t* faces[] = {L"Microsoft YaHei UI"};
            static const auto face = detail::FirstInstalledFace(faces, ARRAYSIZE(faces));
            return face;
        }
        case SUBLANG_CHINESE_TRADITIONAL:
        case SUBLANG_CHINESE_HONGKONG:
        case SUBLANG_CHINESE_MACAU: {
            constexpr const wchar_t* faces[] = {L"Microsoft JhengHei UI"};
            static const auto face = detail::FirstInstalledFace(faces, ARRAYSIZE(faces));
            return face;
        }
        }
        break;
    case LANG_ENGLISH: {
        constexpr const wchar_t* faces[] = {L"Segoe UI Variable Text", L"Segoe UI Variable", L"Segoe UI"};
        static const auto face = detail::FirstInstalledFace(faces, ARRAYSIZE(faces));
        return face;
    }
    }
    return detail::MessageFont().lfFaceName;
}

inline HFONT Create(UINT dpi, int pointSize, LONG weight = FW_NORMAL,
                    BOOL italic = FALSE, BOOL underline = FALSE) {
    static const auto face = SelectFace(::GetUserDefaultLangID());
    const auto& messageFont = detail::MessageFont();
    LOGFONTW font{};
    if (face == messageFont.lfFaceName) {
        font = messageFont;
    } else {
        font.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(font.lfFaceName, face);
    }
    font.lfHeight = -MulDiv(pointSize, static_cast<int>(dpi), 72);
    font.lfWidth = 0;
    font.lfWeight = weight;
    font.lfItalic = italic;
    font.lfUnderline = underline;
    font.lfStrikeOut = FALSE;
    font.lfQuality = CLEARTYPE_QUALITY;
    CFont result;
    result.CreateFontIndirect(&font);
    return result.Detach();
}

} // namespace UiFont
