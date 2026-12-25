#include "MainWindow.h"
#include "Constants.h"
#include "GdiScope.h"
#include "Localization.h"
#include "PinKeys.h"
#include "SettingsWindow.h"
#include "TrayIcon.h"
#include "UiFont.h"

#include <shellapi.h>
#include <shellscalingapi.h>
#include <imm.h>
#include <atltypes.h>

#include <algorithm>
#include <array>

namespace {

constexpr UINT kTrayIconId = 1;
constexpr int kSearchControlId = IDC_HISTORY_SEARCH;
constexpr int kHistoryListControlId = IDC_HISTORY_LIST;

constexpr int kHistoryFooterGap = 6;
constexpr int kHistorySectionGap = 6;
constexpr int kResizeBorder = 8;

UINT DpiForMonitor(HMONITOR monitor) {
    if (monitor != nullptr) {
        UINT dpi_x = USER_DEFAULT_SCREEN_DPI;
        UINT dpi_y = USER_DEFAULT_SCREEN_DPI;
        if (SUCCEEDED(::GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y)) && dpi_x > 0) {
            return dpi_x;
        }
    }
    return USER_DEFAULT_SCREEN_DPI;
}

std::wstring DisplayVersion(std::wstring_view version) {
    if (!version.empty() && (version.front() == L'v' || version.front() == L'V')) {
        return std::wstring(version);
    }
    return L"v" + std::wstring(version);
}

bool OpenReleasePage(HWND owner, std::wstring_view url) {
    const std::wstring target(url);
    const HINSTANCE result = ::ShellExecuteW(
        owner,
        L"open",
        target.c_str(),
        nullptr,
        nullptr,
        SW_SHOWNORMAL
    );
    return reinterpret_cast<INT_PTR>(result) > 32;
}

std::wstring ReadWindowText(CWindow window) {
    if (window.m_hWnd == nullptr) {
        return {};
    }
    const int length = window.GetWindowTextLength();
    if (length <= 0) {
        return {};
    }
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    const int copied = window.GetWindowText(text.data(), length + 1);
    text.resize(static_cast<size_t>(std::max(copied, 0)));
    return text;
}

void ShowRuntimeError(
    HWND owner,
    std::string_view error,
    UINT title_resource,
    UINT fallback_message_resource
) {
    const std::wstring message = error.empty()
        ? Localization::Text(fallback_message_resource)
        : Localization::FromUtf8(error);
    const std::wstring title = Localization::Text(title_resource);
    ::MessageBoxW(owner, message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
}

bool IsShiftKey(WPARAM key) {
    return key == VK_SHIFT || key == VK_LSHIFT || key == VK_RSHIFT;
}

bool ForceForeground(HWND window) {
    if (window == nullptr) {
        return false;
    }
    if (::GetForegroundWindow() == window) {
        return true;
    }
    const HWND previous = ::GetForegroundWindow();
    const DWORD previous_thread = previous != nullptr
        ? ::GetWindowThreadProcessId(previous, nullptr)
        : 0;
    const DWORD current_thread = ::GetCurrentThreadId();
    const bool attached = previous_thread != 0 && previous_thread != current_thread &&
        ::AttachThreadInput(current_thread, previous_thread, TRUE) != FALSE;
    ::SetForegroundWindow(window);
    ::BringWindowToTop(window);
    const bool foreground = ::GetForegroundWindow() == window;
    if (attached) {
        ::AttachThreadInput(current_thread, previous_thread, FALSE);
    }
    if (!foreground && previous != nullptr && ::IsWindow(previous) &&
        ::GetForegroundWindow() != previous) {
        ::SetForegroundWindow(previous);
    }
    return foreground;
}

bool HasPendingKeyboardInput(HWND window) {
    if (window == nullptr || !::IsWindow(window)) {
        return false;
    }
    // Treat active IME composition as pending input (L-14).
    if (const HIMC context = ::ImmGetContext(window); context != nullptr) {
        const LONG composing =
            ::ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
        ::ImmReleaseContext(window, context);
        if (composing > 0) {
            return true;
        }
    }
    MSG message{};
    if (::PeekMessageW(&message, window, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE) != FALSE) {
        return true;
    }
    return ::PeekMessageW(
               &message,
               window,
               WM_IME_STARTCOMPOSITION,
               WM_IME_KEYLAST,
               PM_NOREMOVE
           ) != FALSE;
}

// Resolve paste action based on modifier keys
std::pair<bool, bool> ResolvePasteAction(bool paste_default, bool plain_default,
                                         bool ctrl, bool alt, bool shift) {
    bool paste = paste_default;
    bool plain = plain_default;

    if (ctrl && !alt && !shift) {
        paste = paste_default;
        plain = plain_default;
    } else if (alt && !ctrl && !shift) {
        paste = !paste_default;
        plain = plain_default;
    } else if (ctrl && shift && !alt) {
        paste = paste_default;
        plain = !plain_default;
    } else if (alt && shift && !ctrl) {
        paste = !paste_default;
        plain = !plain_default;
    } else {
        paste = paste_default;
        plain = plain_default;
    }

    return {paste, plain};
}

constexpr int kTrayHitPadDip = 12;
constexpr int kTrayReshowPadDip = 40;
constexpr DWORD kTrayReshowWindowMs = 300;

int ScaleDip(HWND window, int dip) {
    const UINT dpi = window != nullptr ? UiFont::DpiForWindow(window) : USER_DEFAULT_SCREEN_DPI;
    return ::MulDiv(dip, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI);
}

bool PointInInflatedRect(RECT rect, POINT point, int pad) {
    ::InflateRect(&rect, pad, pad);
    return ::PtInRect(&rect, point) != FALSE;
}

// The overflow flyout is not covered by Shell_NotifyIconGetRect until it is
// open, and the reported rect can be the chevron instead of the icon.
bool IsOverflowTrayWindow(HWND window) {
    HWND current = window;
    for (int depth = 0; depth < 8 && current != nullptr; ++depth) {
        wchar_t name[80];
        const int length = ::GetClassNameW(current, name, 80);
        if (length > 0 &&
            (::lstrcmpW(name, L"NotifyIconOverflowWindow") == 0 ||
             ::lstrcmpW(name, L"TopLevelWindowForOverflowXamlIsland") == 0)) {
            return true;
        }
        current = ::GetParent(current);
    }
    return false;
}

} // namespace

MainWindow::MainWindow(
    StorageWorker &storage,
    PreviewWorker &preview,
    ThumbnailWorker &thumbnails,
    AppSettings settings,
    StorageWorker::IgnoreLists ignored_lists,
    bool isolated
)
    : m_storage(storage),
      m_thumbnailWorker(thumbnails),
      m_settings(std::move(settings)),
      m_suppressClearAlert(storage.LoadSuppressClearAlert()),
      m_ignoredLists(std::move(ignored_lists)),
      m_previewWorker(preview),
      m_applicationController(storage, preview, thumbnails, m_settings),
      m_historyRenderer(m_settings),
      m_keyboardHandler(m_settings),
      m_search(this, kSearchControlMessageMap),
      m_previewToggle(this, kMenuButtonMessageMap),
      m_footerClear(this, kMenuButtonMessageMap),
      m_footerSettings(this, kMenuButtonMessageMap),
      m_footerAbout(this, kMenuButtonMessageMap),
      m_footerExit(this, kMenuButtonMessageMap),
      m_isolated(isolated) {
    m_applicationController.SetUiCallbacks(
        [this](std::uint32_t updates) { RequestUiUpdate(updates); },
        [this] { return m_popupVisible; }
    );
}

MainWindow::~MainWindow() {
    Shutdown();
}

bool MainWindow::Initialize() {
    if (m_exiting || m_initialized) {
        return !m_exiting;
    }
    const HWND background = m_backgroundWindow.Create(nullptr, CWindow::rcDefault,
        nullptr, WS_POPUP, WS_EX_TOOLWINDOW);
    if (background == nullptr) {
        m_initializationError = Localization::Text(IDS_INIT_WINDOW_ERROR) +
            std::to_wstring(::GetLastError());
        return false;
    }
    m_pasteController.SetOwner(background);
    m_applicationController.AttachWindow(background);
    if (!m_applicationController.InitializeClipboard(background, m_ignoredLists)) {
        m_initializationError = Localization::Text(IDS_MAIN_INIT_CLIPBOARD_ERROR);
        Shutdown();
        return false;
    }
    m_keyboardHandler.SetHotkeyWindow(background);
    if (!m_isolated && !m_keyboardHandler.InstallOpenHotkeyHook(AppConstants::HotKey::kOpenPopup)) {
        ::MessageBoxW(background,
            Localization::Text(IDS_MAIN_HOTKEY_HOOK_ERROR).c_str(),
            Localization::Text(IDS_MAIN_INIT_CONTROL_ERROR).c_str(), MB_OK | MB_ICONWARNING);
    }
    if (!m_isolated && m_settings.check_for_updates) {
        StartUpdateCheck(UpdateCheckMode::Automatic);
    }
    m_initialized = true;
    return true;
}

void MainWindow::Shutdown() {
    m_exiting = true;
    if (m_trayMenuShowing) {
        ::EndMenu();
    }
    RemoveTrayIcon();
    if (m_settingsWindow != nullptr) {
        m_settingsWindow->DestroyForOwner();
    }
    m_keyboardHandler.Shutdown();
    m_applicationController.Shutdown();
    if (m_hWnd != nullptr && !m_creatingDialog) {
        DestroyWindow();
    }
    if (m_backgroundWindow.m_hWnd != nullptr) {
        m_backgroundWindow.DestroyWindow();
    }
    m_initialized = false;
}

void MainWindow::DrawSearchCue(CDC dc) const {
    if (dc.m_hDC == nullptr || m_search.m_hWnd == nullptr ||
        ::GetFocus() == m_search.m_hWnd || m_search.GetWindowTextLength() != 0) {
        return;
    }

    CRect rect;
    m_search.GetClientRect(&rect);
    const DWORD margins = m_search.GetMargins();
    rect.left += LOWORD(margins);
    rect.right -= HIWORD(margins);
    if (rect.right <= rect.left || rect.bottom <= rect.top) {
        return;
    }

    ScopedDcState dc_state(dc.m_hDC);
    const HFONT font = m_historyRenderer.GetNormalFont();
    ScopedGdiObjectSelection font_selection(
        dc.m_hDC,
        font != nullptr ? font : ::GetStockObject(DEFAULT_GUI_FONT)
    );
    const int previous_mode = dc.SetBkMode(TRANSPARENT);
    const COLORREF previous_color = dc.SetTextColor(::GetSysColor(COLOR_GRAYTEXT));
    const std::wstring cue = Localization::Text(IDS_MAIN_SEARCH_CUE);
    dc.DrawText(cue.c_str(), -1, &rect,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    dc.SetTextColor(previous_color);
    dc.SetBkMode(previous_mode);
}

bool MainWindow::IsSearchClearHit(POINT point) const {
    return m_search.m_hWnd != nullptr && m_search.IsWindowVisible() != FALSE &&
        m_searchHeader.showSearch && !ReadWindowText(m_search).empty() &&
        ::PtInRect(&m_searchHeader.searchClear, point) != FALSE;
}

void MainWindow::ClearSearch() {
    if (m_search.m_hWnd == nullptr) {
        return;
    }
    m_search.SetWindowText(L"");
    RequestUiUpdate(AppConstants::UiUpdate::kHistory | AppConstants::UiUpdate::kLayout);
    m_keyboardHandler.FocusSearchOrPopup(m_search, m_hWnd,
        m_search.IsWindowVisible() != FALSE);
}

CButton* MainWindow::CurrentMenuButton() noexcept {
    if (m_footerClear.GetCurrentMessage() != nullptr) return &m_footerClear;
    if (m_footerSettings.GetCurrentMessage() != nullptr) return &m_footerSettings;
    if (m_footerAbout.GetCurrentMessage() != nullptr) return &m_footerAbout;
    if (m_footerExit.GetCurrentMessage() != nullptr) return &m_footerExit;
    if (m_previewToggle.GetCurrentMessage() != nullptr) return &m_previewToggle;
    return nullptr;
}

LRESULT MainWindow::HandleMenuButtonKey(UINT message, WPARAM key, BOOL& handled) {
    CButton* button = CurrentMenuButton();
    if (button == nullptr) {
        handled = FALSE;
        return 0;
    }

    RequestFooterUpdateForKeyMessage(message, key);
    if (message != WM_KEYDOWN && message != WM_SYSKEYDOWN) {
        handled = FALSE;
        return 0;
    }
    if (key == VK_RETURN && button == &m_previewToggle) {
        OnPreviewToggleButton(BN_CLICKED, IDC_HISTORY_PREVIEW, m_previewToggle.m_hWnd, handled);
        return 0;
    }
    if (m_keyboardHandler.HandlePopupKey(key, m_search, m_items)) {
        handled = TRUE;
        return 0;
    }

    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnSearchControlKeyDown(UINT message, WPARAM key, LPARAM, BOOL& handled) {
    RequestFooterUpdateForKeyMessage(message, key);
    if (message != WM_KEYDOWN && message != WM_SYSKEYDOWN) {
        handled = FALSE;
        return 0;
    }
    if (message == WM_KEYDOWN && key == 'U' &&
        !m_keyboardHandler.IsComposing(m_search) &&
        (::GetKeyState(VK_CONTROL) & 0x8000) != 0 && !ReadWindowText(m_search).empty()) {
        ClearSearch();
        handled = TRUE;
        return 0;
    }
    if (!m_keyboardHandler.IsComposing(m_search) &&
        m_keyboardHandler.HandlePopupKey(key, m_search, m_items)) {
        handled = TRUE;
        return 0;
    }
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnSearchControlChar(UINT, WPARAM character, LPARAM, BOOL& handled) {
    if (m_keyboardHandler.ShouldIgnoreShortcutChar(character)) {
        handled = TRUE;
        return 0;
    }
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnSearchControlImeStart(UINT, WPARAM, LPARAM, BOOL& handled) {
    m_keyboardHandler.SetImeComposing(true);
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnSearchControlImeEnd(UINT, WPARAM, LPARAM, BOOL& handled) {
    m_keyboardHandler.SetImeComposing(false);
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnSearchControlFocusChanged(UINT message, WPARAM wParam, LPARAM lParam,
                                               BOOL& handled) {
    const LRESULT result = m_search.DefWindowProc(message, wParam, lParam);
    m_search.Invalidate(TRUE);
    handled = TRUE;
    return result;
}

LRESULT MainWindow::OnSearchControlPaint(UINT message, WPARAM wParam, LPARAM lParam,
                                        BOOL& handled) {
    const LRESULT result = m_search.DefWindowProc(message, wParam, lParam);
    if (m_search.GetWindowTextLength() == 0) {
        CClientDC dc(m_search);
        DrawSearchCue(dc);
    }
    handled = TRUE;
    return result;
}

LRESULT MainWindow::OnMenuButtonMouseMove(UINT, WPARAM, LPARAM, BOOL& handled) {
    CButton* button = CurrentMenuButton();
    if (button == nullptr || !m_keyboardHandler.MouseCanSelect()) {
        handled = FALSE;
        return 0;
    }

    auto buttons = FooterButtons();
    const auto it = std::find_if(buttons.begin(), buttons.end(), [button](const CButton& item) {
        return item.m_hWnd == button->m_hWnd;
    });
    if (it != buttons.end()) {
        m_keyboardHandler.SetActiveFooter(static_cast<int>(it - buttons.begin()), m_items);
    }
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnMenuButtonKeyDown(UINT message, WPARAM key, LPARAM, BOOL& handled) {
    return HandleMenuButtonKey(message, key, handled);
}

LRESULT MainWindow::OnMenuButtonChar(UINT, WPARAM character, LPARAM, BOOL& handled) {
    if (m_keyboardHandler.ShouldIgnoreShortcutChar(character)) {
        handled = TRUE;
        return 0;
    }
    if (character >= 0x20 && character != 0x7f) {
        m_keyboardHandler.TypeToSearch(character, m_search);
        handled = TRUE;
    } else {
        handled = FALSE;
    }
    return 0;
}

std::array<CButton, AppConstants::UI::kFooterButtonCount> MainWindow::FooterButtons() const {
    return {m_footerClear, m_footerSettings, m_footerAbout, m_footerExit};
}

void MainWindow::RedrawHistoryLists() {
    // A resized owner-draw list can retain pixels from the previous item
    // width. Repaint the complete visible list after its final geometry is set.
    // HistoryListControls owns these wrappers and their ATL thunks.
    for (CListBox* list : {
             &m_historyListControls.HistoryListWindow(),
             &m_historyListControls.PinsListWindow()
         }) {
        if (list->m_hWnd == nullptr || !list->IsWindowVisible()) {
            continue;
        }
        list->RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE);
    }
}

void MainWindow::RedrawFooterButtons() {
    for (CButton button : FooterButtons()) {
        if (button.m_hWnd == nullptr || !button.IsWindowVisible()) {
            continue;
        }
        button.RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE);
    }
}

bool MainWindow::BindControls() {
    const HWND search = GetDlgItem(kSearchControlId);
    const HWND history = GetDlgItem(kHistoryListControlId);
    const HWND pins = GetDlgItem(IDC_HISTORY_PINS);
    const HWND previewToggle = GetDlgItem(IDC_HISTORY_PREVIEW);
    const HWND footerClear = GetDlgItem(IDC_HISTORY_CLEAR);
    const HWND footerSettings = GetDlgItem(IDC_HISTORY_SETTINGS);
    const HWND footerAbout = GetDlgItem(IDC_HISTORY_ABOUT);
    const HWND footerExit = GetDlgItem(IDC_HISTORY_EXIT);

    if (search == nullptr || history == nullptr || pins == nullptr || previewToggle == nullptr ||
        footerClear == nullptr || footerSettings == nullptr || footerAbout == nullptr ||
        footerExit == nullptr) {
        m_initializationError = Localization::Text(IDS_MAIN_INIT_RESOURCE_ERROR);
        return false;
    }
    if (!m_search.SubclassWindow(search) ||
        !m_historyListControls.HistoryListWindow().SubclassWindow(history) ||
        !m_historyListControls.PinsListWindow().SubclassWindow(pins) ||
        !m_previewToggle.SubclassWindow(previewToggle) ||
        !m_footerClear.SubclassWindow(footerClear) ||
        !m_footerSettings.SubclassWindow(footerSettings) ||
        !m_footerAbout.SubclassWindow(footerAbout) ||
        !m_footerExit.SubclassWindow(footerExit)) {
        m_initializationError = Localization::Text(IDS_MAIN_INIT_BIND_ERROR);
        return false;
    }

    ApplyHistoryFonts();

    // Remove borders
    const UINT frameUpdateFlags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
        SWP_NOACTIVATE | SWP_FRAMECHANGED;
    m_search.ModifyStyle(WS_BORDER | ES_MULTILINE, ES_AUTOHSCROLL, frameUpdateFlags);
    m_search.ModifyStyleEx(WS_EX_CLIENTEDGE, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    for (CListBox* control : {
             &m_historyListControls.HistoryListWindow(),
             &m_historyListControls.PinsListWindow()
         }) {
        control->ModifyStyle(WS_BORDER, 0, frameUpdateFlags);
        control->ModifyStyleEx(WS_EX_CLIENTEDGE, 0, frameUpdateFlags);
    }

    m_previewToggle.SetWindowText(Localization::Text(IDS_MAIN_PREVIEW).c_str());
    m_footerSettings.SetWindowText(Localization::Text(IDS_MAIN_SETTINGS).c_str());
    m_footerAbout.SetWindowText(Localization::Text(IDS_MAIN_ABOUT).c_str());
    m_footerExit.SetWindowText(Localization::Text(IDS_MAIN_EXIT).c_str());
    UpdateFooterControls();
    m_previewTip = Localization::Format(
        IDS_MAIN_PREVIEW_TOOLTIP,
        {HotKeyToText(m_settings.preview_hotkey)}
    );

    RECT tooltipRect{};
    m_tooltips.Create(m_hWnd, tooltipRect, nullptr, WS_POPUP | TTS_ALWAYSTIP, WS_EX_TOPMOST);
    TOOLINFOW previewInfo{sizeof(previewInfo)};
    previewInfo.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    previewInfo.hwnd = m_hWnd;
    previewInfo.uId = reinterpret_cast<UINT_PTR>(m_previewToggle.m_hWnd);
    previewInfo.lpszText = m_previewTip.data();
    m_tooltips.AddTool(&previewInfo);

    m_historyListControls.Configure(
        m_keyboardHandler,
        m_historyRenderer,
        m_search.m_hWnd,
        m_items,
        m_searchQuery,
        m_loadingList,
        m_popupVisible,
        [this](UINT message, WPARAM key) {
            RequestFooterUpdateForKeyMessage(message, key);
        },
        [this](int index) { PasteItem(index); },
        [this](sqlite3_int64 item_id) {
            if (IsPreviewVisible()) {
                ShowPreviewForItem(item_id);
            } else {
                SchedulePreviewForItem(item_id);
            }
        },
        m_settings.image_max_height
    );

    // The empty-state cue is painted by the search edit's WTL alternate map so it shares the edit's
    // actual client rectangle and vertical-centering rules.

    return true;
}

void MainWindow::ApplyHistoryFonts() {
    const HFONT font = m_historyRenderer.GetNormalFont();
    m_search.SetFont(font, TRUE);
    m_historyListControls.HistoryListWindow().SetFont(font, TRUE);
    m_historyListControls.PinsListWindow().SetFont(font, TRUE);
    m_footerClear.SetFont(font, TRUE);
    m_footerSettings.SetFont(font, TRUE);
    m_footerAbout.SetFont(font, TRUE);
    m_footerExit.SetFont(font, TRUE);
    m_previewToggle.SetFont(font, TRUE);
}

void MainWindow::LayoutHistoryControls() {
    if (m_search.m_hWnd == nullptr ||
        m_historyListControls.HistoryListWindow().m_hWnd == nullptr || !IsWindow()) return;
    RECT client{};
    GetClientRect(&client);
    const SearchHeaderLayout::Metrics headerMetrics =
        SearchHeaderLayout::ForDpi(UiFont::DpiForWindow(m_hWnd));
    const int historyItemHeight = SearchHeaderLayout::Scale(
        AppConstants::UI::kHistoryItemHeight,
        UiFont::DpiForWindow(m_hWnd)
    );
    m_historyListControls.RefreshItemHeights();
    const int margin = headerMetrics.windowMargin;
    const int width = std::max(1L, client.right - 2 * margin);
    const bool header = m_search.IsWindowVisible() != FALSE;
    int titleWidth = 0;

    if (header && m_settings.show_title) {
        CClientDC dc(m_hWnd);
        const HFONT font = m_historyRenderer.GetSmallFont();
        ScopedGdiObjectSelection font_selection(
            dc.m_hDC,
            font != nullptr ? font : ::GetStockObject(DEFAULT_GUI_FONT)
        );
        SIZE textSize{};
        if (dc.GetTextExtent(L"maccy", 5, &textSize)) {
            titleWidth = textSize.cx + headerMetrics.titlePadding;
        }
    }

    const SearchHeaderLayout::Geometry headerLayout =
        SearchHeaderLayout::Calculate(client, titleWidth, header, headerMetrics);

    const int top = margin + (header ? headerMetrics.height + headerMetrics.contentGap : 0);
    const int footerHeight = m_settings.show_footer
        ? kHistoryFooterGap + historyItemHeight * AppConstants::UI::kFooterButtonCount
        : 0;
    const int bottom = std::max(
        top + 1,
        static_cast<int>(client.bottom) - margin - footerHeight
    );
    const int available = std::max(1, bottom - top);
    const int pinCount = m_historyListControls.PinsListWindow().GetCount();
    const int historyCount = m_historyListControls.HistoryListWindow().GetCount();
    const bool havePins = pinCount > 0;
    const bool haveHistory = historyCount > 0;
    const int gap = havePins && haveHistory ? kHistorySectionGap : 0;
    const int pinContentHeight = m_historyListControls.TotalHeightPixels(
        m_historyListControls.PinsListWindow()
    );
    const int requestedPinsHeight = std::max(historyItemHeight, pinContentHeight);
    const int pinsHeight = havePins
        ? std::min(requestedPinsHeight, haveHistory
            ? std::max(1, available - gap - historyItemHeight)
            : available)
        : 0;
    const int historyHeight = haveHistory ? std::max(1, available - pinsHeight - gap) : 1;
    const bool pinsAtBottom = m_settings.pin_to == PinPosition::Bottom;
    const int pinTop = pinsAtBottom && haveHistory ? top + historyHeight + gap : top;
    const int historyTop = !pinsAtBottom && havePins ? top + pinsHeight + gap : top;

    m_searchHeader = headerLayout;

    if (header) {
        const auto place = [](CWindow& control, const RECT& rect) {
            control.SetWindowPos(nullptr, rect.left, rect.top,
                rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        };
        place(m_search, headerLayout.searchEdit);
        place(m_previewToggle, headerLayout.preview);
    } else {
        m_search.SetWindowPos(nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
        m_previewToggle.SetWindowPos(nullptr, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    }

    m_previewToggle.ShowWindow(header ? SW_SHOW : SW_HIDE);

    m_historyListControls.PinsListWindow().SetWindowPos(nullptr, margin, pinTop, width, pinsHeight,
        SWP_NOZORDER | SWP_NOACTIVATE);
    m_historyListControls.PinsListWindow().ShowWindow(havePins ? SW_SHOW : SW_HIDE);
    m_historyListControls.HistoryListWindow().SetWindowPos(nullptr, margin, historyTop, width, historyHeight,
        SWP_NOZORDER | SWP_NOACTIVATE);
    m_historyListControls.HistoryListWindow().ShowWindow(haveHistory || !havePins ? SW_SHOW : SW_HIDE);

    m_pinSeparatorY = gap ? (pinsAtBottom ? pinTop - gap / 2 : historyTop - gap / 2) : -1;
    m_footerSeparatorY = m_settings.show_footer ? bottom + 5 : -1;

    auto buttons = FooterButtons();
    for (int i = 0; i < 4; ++i) {
        buttons[i].SetWindowPos(nullptr, margin,
                                bottom + kHistoryFooterGap + i * historyItemHeight,
                                width, historyItemHeight,
                                SWP_NOZORDER | SWP_NOACTIVATE);
        buttons[i].ShowWindow(m_settings.show_footer ? SW_SHOW : SW_HIDE);
    }

    UpdateFooterControls();
    RedrawHistoryLists();
    RedrawFooterButtons();
    Invalidate(TRUE);
}

void MainWindow::ApplyHistoryVisibility() {
    if (m_search.m_hWnd == nullptr) return;
    const bool hasQuery = !ReadWindowText(m_search).empty();
    const bool show_search = m_settings.show_search &&
        (m_settings.search_visibility == SearchVisibility::Always || hasQuery);
    SetHistorySearchVisible(show_search);
    LayoutHistoryControls();
}

void MainWindow::SetHistorySearchVisible(bool visible) {
    if (m_search.m_hWnd == nullptr || !m_search.IsWindow()) return;
    m_search.ShowWindow(visible ? SW_SHOW : SW_HIDE);
}

void MainWindow::UpdateFooterControls() {
    if (m_footerClear.m_hWnd == nullptr) return;
    const bool all = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    const std::wstring caption = Localization::Text(
        all ? IDS_MAIN_CLEAR_ALL_HISTORY : IDS_MAIN_CLEAR_HISTORY
    );
    if (ReadWindowText(m_footerClear) != caption) {
        m_footerClear.SetWindowText(caption.c_str());
    }
}

void MainWindow::RequestFooterUpdateForKeyMessage(UINT message, WPARAM key) {
    const bool key_down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
    const bool key_up = message == WM_KEYUP || message == WM_SYSKEYUP;
    if (key_up || (key_down && IsShiftKey(key))) {
        RequestUiUpdate(AppConstants::UiUpdate::kFooter);
    }
}

bool MainWindow::IsOurWindow(HWND window) const {
    if (window == nullptr) return false;
    return window == m_hWnd || window == m_backgroundWindow.m_hWnd || window == m_search.m_hWnd ||
        window == m_historyListControls.HistoryListWindow().m_hWnd ||
        ::IsChild(m_hWnd, window) ||
        (m_previewWindow.m_hWnd != nullptr &&
         (window == m_previewWindow.m_hWnd ||
          ::GetAncestor(window, GA_ROOT) == m_previewWindow.m_hWnd)) ||
        (m_settingsWindow != nullptr && window == m_settingsWindow->Window());
}

MainWindow* MainWindow::s_dismissHookOwner = nullptr;
HHOOK MainWindow::s_popupMouseHook = nullptr;

bool MainWindow::GetTrayIconRect(RECT &rect) const {
    RECT current{};
    if (m_trayIcon.IsAdded() && m_trayIcon.GetRect(current) &&
        current.right > current.left && current.bottom > current.top) {
        m_cachedTrayRect = current;
        m_hasCachedTrayRect = true;
    }
    if (!m_hasCachedTrayRect) {
        return false;
    }
    rect = m_cachedTrayRect;
    return true;
}

bool MainWindow::IsTrayPoint(POINT screen_point, int dip_pad) const {
    RECT tray{};
    if (!GetTrayIconRect(tray)) {
        return false;
    }
    return PointInInflatedRect(tray, screen_point, ScaleDip(m_hWnd, dip_pad));
}

bool MainWindow::IsPointInPopupUi(POINT screen_point) const {
    // WH_MOUSE_LL points are physical pixels. WindowFromPhysicalPoint matches
    // them; WindowFromPoint does not once a monitor is not at system DPI.
    const HWND hit = ::WindowFromPhysicalPoint(screen_point);
    if (IsOurWindow(hit) || IsOverflowTrayWindow(hit)) {
        return true;
    }
    return IsTrayPoint(screen_point, kTrayHitPadDip);
}

bool MainWindow::ConsumeDuplicateTrayOpen(WPARAM click_anchor) {
    const POINT anchor{GET_X_LPARAM(click_anchor), GET_Y_LPARAM(click_anchor)};
    const bool same_gesture = m_outsideDismissTick != 0 && !m_popupVisible &&
        ::GetTickCount() - m_outsideDismissTick <= kTrayReshowWindowMs &&
        IsTrayPoint(m_outsideDismissPoint, kTrayReshowPadDip) &&
        IsTrayPoint(anchor, kTrayReshowPadDip);
    m_outsideDismissTick = 0;
    return same_gesture;
}

void MainWindow::FocusPopupForTyping() {
    if (m_settings.show_search && m_settings.search_visibility == SearchVisibility::Always) {
        SetHistorySearchVisible(true);
        m_search.SetFocus();
        m_search.SetSel(0, -1);
    } else {
        SetFocus();
    }
}

void MainWindow::TogglePopup(PopupPosition popup_position) {
    if (m_popupVisible) {
        DismissPopup();
        return;
    }
    ShowMainWindow(popup_position);
}

void MainWindow::InstallPopupDismissHooks() {
    if (m_dismissHookThread != nullptr) {
        return;
    }
    if (s_dismissHookOwner != nullptr && s_dismissHookOwner != this) {
        return;
    }
    s_dismissHookOwner = this;
    m_dismissHookReady = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (m_dismissHookReady == nullptr) {
        s_dismissHookOwner = nullptr;
        return;
    }
    m_dismissHookThread = ::CreateThread(nullptr, 0, PopupMouseHookThread, this, 0, nullptr);
    if (m_dismissHookThread == nullptr) {
        ::CloseHandle(m_dismissHookReady);
        m_dismissHookReady = nullptr;
        s_dismissHookOwner = nullptr;
        return;
    }
    ::WaitForSingleObject(m_dismissHookReady, 3000);
    ::CloseHandle(m_dismissHookReady);
    m_dismissHookReady = nullptr;
    if (s_popupMouseHook == nullptr) {
        ::WaitForSingleObject(m_dismissHookThread, 1000);
        ::CloseHandle(m_dismissHookThread);
        m_dismissHookThread = nullptr;
        m_dismissHookThreadId = 0;
        if (s_dismissHookOwner == this) {
            s_dismissHookOwner = nullptr;
        }
    }
}

void MainWindow::UninstallPopupDismissHooks() {
    const DWORD thread_id = m_dismissHookThreadId;
    const HANDLE thread = m_dismissHookThread;
    m_dismissHookThread = nullptr;
    m_dismissHookThreadId = 0;
    if (thread_id != 0) {
        ::PostThreadMessageW(thread_id, WM_QUIT, 0, 0);
    }
    if (thread != nullptr) {
        ::WaitForSingleObject(thread, 3000);
        ::CloseHandle(thread);
    }
    s_popupMouseHook = nullptr;
    if (s_dismissHookOwner == this) {
        s_dismissHookOwner = nullptr;
    }
}

DWORD WINAPI MainWindow::PopupMouseHookThread(LPVOID parameter) {
    auto *window = static_cast<MainWindow *>(parameter);
    MSG pending{};
    ::PeekMessageW(&pending, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
    window->m_dismissHookThreadId = ::GetCurrentThreadId();
    s_popupMouseHook = ::SetWindowsHookExW(
        WH_MOUSE_LL,
        PopupMouseHookProc,
        ::GetModuleHandleW(nullptr),
        0
    );
    if (window->m_dismissHookReady != nullptr) {
        ::SetEvent(window->m_dismissHookReady);
    }
    if (s_popupMouseHook == nullptr) {
        return 0;
    }
    MSG message{};
    while (::GetMessageW(&message, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&message);
        ::DispatchMessageW(&message);
    }
    ::UnhookWindowsHookEx(s_popupMouseHook);
    s_popupMouseHook = nullptr;
    return 0;
}

LRESULT CALLBACK MainWindow::PopupMouseHookProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION) {
        const bool button_down =
            wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN ||
            wParam == WM_MBUTTONDOWN || wParam == WM_NCLBUTTONDOWN ||
            wParam == WM_NCRBUTTONDOWN || wParam == WM_NCMBUTTONDOWN;
        if (button_down) {
            MainWindow *owner = s_dismissHookOwner;
            const auto *info = reinterpret_cast<const MSLLHOOKSTRUCT *>(lParam);
            if (owner != nullptr && owner->m_hWnd != nullptr && info != nullptr) {
                ::PostMessageW(
                    owner->m_hWnd,
                    AppConstants::kPopupDismissMessage,
                    static_cast<WPARAM>(static_cast<LONG_PTR>(info->pt.x)),
                    static_cast<LPARAM>(info->pt.y)
                );
            }
        }
    }
    return ::CallNextHookEx(s_popupMouseHook, code, wParam, lParam);
}

int MainWindow::PopupWidth(UINT dpi) const {
    const int baseWidth = std::clamp(
        m_settings.logical_window_width,
        AppConstants::UI::kMinimumPopupWidth,
        AppConstants::UI::kMaximumPopupWidth
    );
    return std::clamp(
        SearchHeaderLayout::Scale(baseWidth, dpi),
        SearchHeaderLayout::Scale(AppConstants::UI::kMinimumPopupWidth, dpi),
        SearchHeaderLayout::Scale(AppConstants::UI::kMaximumPopupWidth, dpi)
    );
}

int MainWindow::PopupHeight(UINT dpi) const {
    const int baseHeight = std::clamp(
        m_settings.logical_window_height,
        AppConstants::UI::kMinimumPopupHeight,
        AppConstants::UI::kMaximumPopupHeight
    );
    return std::clamp(
        SearchHeaderLayout::Scale(baseHeight, dpi),
        SearchHeaderLayout::Scale(AppConstants::UI::kMinimumPopupHeight, dpi),
        SearchHeaderLayout::Scale(AppConstants::UI::kMaximumPopupHeight, dpi)
    );
}

HMONITOR MainWindow::SelectedMonitor() const {
    POINT cursor{};
    GetCursorPos(&cursor);
    if (m_settings.popup_screen == 0) {
        return MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    }

    struct MonitorSearch {
        int wanted = 0;
        int current = 0;
        HMONITOR result = nullptr;
    } search{m_settings.popup_screen, 0, nullptr};
    EnumDisplayMonitors(
        nullptr,
        nullptr,
        [](HMONITOR monitor, HDC, LPRECT, LPARAM data) -> BOOL {
            auto* search = reinterpret_cast<MonitorSearch*>(data);
            ++search->current;
            if (search->current == search->wanted) {
                search->result = monitor;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&search)
    );
    return search.result != nullptr
        ? search.result
        : MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
}

void MainWindow::PositionPopup(PopupPosition popup_position) {
    POINT cursor{};
    GetCursorPos(&cursor);
    RECT target{};
    const bool has_target = m_pasteController.GetTargetWindow() != nullptr
        && ::IsWindow(m_pasteController.GetTargetWindow())
        && ::GetWindowRect(m_pasteController.GetTargetWindow(), &target) == TRUE;
    const HMONITOR selected_monitor = SelectedMonitor();
    HMONITOR monitor = selected_monitor;
    RECT tray_rect{};
    switch (popup_position) {
    case PopupPosition::WindowCenter:
        if (has_target) {
            monitor = MonitorFromRect(&target, MONITOR_DEFAULTTONEAREST);
        }
        break;
    case PopupPosition::LastPosition:
        if (m_settings.popup_x != 0 || m_settings.popup_y != 0) {
            const POINT saved_point{m_settings.popup_x, m_settings.popup_y};
            monitor = MonitorFromPoint(saved_point, MONITOR_DEFAULTTONEAREST);
        }
        break;
    case PopupPosition::StatusItem:
        if (m_trayIcon.GetRect(tray_rect)) {
            const POINT tray_point{
                (tray_rect.left + tray_rect.right) / 2,
                (tray_rect.top + tray_rect.bottom) / 2
            };
            monitor = MonitorFromPoint(tray_point, MONITOR_DEFAULTTONEAREST);
        }
        break;
    case PopupPosition::ScreenCenter:
    case PopupPosition::Cursor:
    default:
        break;
    }
    MONITORINFO monitor_info{sizeof(monitor_info)};
    if (monitor == nullptr || !GetMonitorInfoW(monitor, &monitor_info)) {
        return;
    }
    const UINT dpi = DpiForMonitor(monitor);
    const int width = PopupWidth(dpi);
    const int height = PopupHeight(dpi);
    const RECT& work_area = monitor_info.rcWork;
    int x = cursor.x;
    int y = cursor.y - height;

    switch (popup_position) {
    case PopupPosition::WindowCenter:
        if (has_target) {
            x = target.left + ((target.right - target.left) - width) / 2;
            y = target.top + ((target.bottom - target.top) - height) / 2;
        } else {
            x = work_area.left + ((work_area.right - work_area.left) - width) / 2;
            y = work_area.top + ((work_area.bottom - work_area.top) - height) / 2;
        }
        break;
    case PopupPosition::ScreenCenter:
        x = work_area.left + ((work_area.right - work_area.left) - width) / 2;
        y = work_area.top + ((work_area.bottom - work_area.top) - height) / 2;
        break;
    case PopupPosition::LastPosition:
        if (m_settings.popup_x != 0 || m_settings.popup_y != 0) {
            x = m_settings.popup_x;
            y = m_settings.popup_y;
        } else {
            x = work_area.left + ((work_area.right - work_area.left) - width) / 2;
            y = work_area.top + ((work_area.bottom - work_area.top) - height) / 2;
        }
        break;
    case PopupPosition::StatusItem: {
        if (tray_rect.left != tray_rect.right || tray_rect.top != tray_rect.bottom) {
            x = tray_rect.left + ((tray_rect.right - tray_rect.left) - width) / 2;
            y = tray_rect.top - height - 6;
        }
        break;
    }
    case PopupPosition::Cursor:
    default:
        // Anchor each axis to the cursor like a Windows context menu. The
        // popup's top-left corner is the preferred anchor; flip only the
        // axis whose preferred side has no room in the work area.
        x = cursor.x <= work_area.right - width ? cursor.x : cursor.x - width;
        y = cursor.y <= work_area.bottom - height ? cursor.y : cursor.y - height;
        break;
    }

    const LONG max_x = std::max<LONG>(work_area.left, work_area.right - width);
    const LONG max_y = std::max<LONG>(work_area.top, work_area.bottom - height);
    x = std::clamp(x, static_cast<int>(work_area.left), static_cast<int>(max_x));
    y = std::clamp(y, static_cast<int>(work_area.top), static_cast<int>(max_y));
    SetWindowPos(HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE);
}

void MainWindow::RefreshHistory(std::wstring_view query) {
    const std::wstring owned_query(query);
    const int search_mode = static_cast<int>(m_settings.search_mode);
    const int sort_by = m_settings.sort_by;
    const bool pins_at_bottom = m_settings.pin_to == PinPosition::Bottom;
    const std::uint64_t generation = ++m_historyGeneration;
    m_loadingList = true;
    m_storage.SearchHistoryAsync(
        owned_query,
        search_mode,
        sort_by,
        pins_at_bottom,
        generation,
        [this, owned_query](std::uint64_t result_generation,
                            std::vector<ClipboardItem> items,
                            std::string error) mutable {
            // Only the latest generation owns m_loadingList; stale results must not clear it.
            if (result_generation != m_historyGeneration) {
                return;
            }
            if (m_exiting || m_hWnd == nullptr || !IsWindow() || m_search.m_hWnd == nullptr ||
                owned_query != ReadWindowText(m_search)) {
                m_loadingList = false;
                return;
            }
            if (!error.empty()) {
                m_loadingList = false;
                ::OutputDebugStringA(error.c_str());
                ::OutputDebugStringA("\n");
                return;
            }
            if (HasPendingKeyboardInput(m_search)) {
                m_deferredHistoryResult = DeferredHistoryResult{
                    result_generation,
                    std::move(owned_query),
                    std::move(items)
                };
                if (::SetTimer(m_hWnd, AppConstants::Timer::kSearchResultCommit,
                               USER_TIMER_MINIMUM, nullptr) != 0) {
                    return;
                }
                ApplyDeferredHistoryResult();
                return;
            }
            KillTimer(AppConstants::Timer::kSearchResultCommit);
            m_deferredHistoryResult.reset();
            ApplyHistoryItems(std::move(owned_query), std::move(items));
        }
    );
}

void MainWindow::ApplyDeferredHistoryResult() {
    KillTimer(AppConstants::Timer::kSearchResultCommit);
    if (!m_deferredHistoryResult.has_value()) {
        return;
    }

    auto result = std::move(*m_deferredHistoryResult);
    m_deferredHistoryResult.reset();
    if (result.generation != m_historyGeneration ||
        m_hWnd == nullptr || !IsWindow() || m_search.m_hWnd == nullptr ||
        result.query != ReadWindowText(m_search)) {
        return;
    }
    ApplyHistoryItems(std::move(result.query), std::move(result.items));
}

void MainWindow::ScheduleThumbnailViewport() {
    if (!m_thumbnailViewportPosted && !m_exiting && m_hWnd != nullptr) {
        m_thumbnailViewportPosted = PostMessage(AppConstants::kThumbnailViewportMessage) != FALSE;
    }
}

void MainWindow::ResetImageThumbnails() {
    ++m_thumbnailGeneration;
    m_thumbnailRows.clear();
    m_thumbnailRequests.clear();
    m_thumbnailFailures.clear();
    m_historyRenderer.ClearImageThumbnails();
}

void MainWindow::LoadImageThumbnails() {
    if (m_loadingList || m_exiting) {
        return;
    }
    using namespace AppConstants::UI;
    const UINT dpi = UiFont::DpiForWindow(m_hWnd);
    const UINT height = static_cast<UINT>(std::clamp(
        SearchHeaderLayout::Scale(m_settings.image_max_height, dpi), 1,
        static_cast<int>(kThumbnailCacheBytes / (4 * kThumbnailMaximumWidth))
    ));
    if (dpi != m_thumbnailDpi || height != m_thumbnailHeight) {
        ResetImageThumbnails();
        m_thumbnailDpi = dpi;
        m_thumbnailHeight = height;
    }

    std::vector<ThumbnailRow> visible;
    std::vector<ThumbnailRow> prefetch;
    m_thumbnailPinsTop = m_historyListControls.PinsListWindow().m_hWnd != nullptr
        ? m_historyListControls.PinsListWindow().GetTopIndex() : LB_ERR;
    m_thumbnailHistoryTop = m_historyListControls.HistoryListWindow().m_hWnd != nullptr
        ? m_historyListControls.HistoryListWindow().GetTopIndex() : LB_ERR;
    for (CListBox *list : {&m_historyListControls.PinsListWindow(), &m_historyListControls.HistoryListWindow()}) {
        if (list->m_hWnd == nullptr) {
            continue;
        }
        const int count = list->GetCount();
        RECT client{};
        list->GetClientRect(&client);
        const int screen = client.bottom - client.top;
        if (count <= 0 || screen <= 0) {
            continue;
        }
        const int top = m_popupVisible ? std::clamp(list->GetTopIndex(), 0, count - 1) : 0;
        const auto append = [&](std::vector<ThumbnailRow> &rows, int row) {
            const auto index = static_cast<size_t>(list->GetItemData(row));
            if (index < m_items.size() && m_items[index].has_image && !m_items[index].has_files) {
                rows.push_back({list, row, index});
            }
        };
        int row = top;
        int pixels = 0;
        for (; row < count && pixels < screen; ++row) {
            append(visible, row);
            pixels += std::max(1, list->GetItemHeight(row));
        }
        if (!m_popupVisible) {
            continue;
        }
        for (; row < count && pixels < 3 * screen; ++row) {
            append(prefetch, row);
            pixels += std::max(1, list->GetItemHeight(row));
        }
        pixels = 0;
        for (row = top - 1; row >= 0 && pixels < screen; --row) {
            append(prefetch, row);
            pixels += std::max(1, list->GetItemHeight(row));
        }
    }
    const size_t visible_rows = visible.size();
    visible.insert(visible.end(), prefetch.begin(), prefetch.end());

    m_thumbnailRows.clear();
    std::vector<sqlite3_int64> nearby;
    size_t reserved = 0;
    size_t visible_count = 0;
    for (size_t i = 0; i < visible.size(); ++i) {
        const auto &row = visible[i];
        const auto &item = m_items[row.item_index];
        if (m_thumbnailFailures.contains(item.id)) {
            continue;
        }
        const auto *bitmap = m_historyRenderer.ImageThumbnail(item.id);
        const size_t cost = bitmap != nullptr
            ? static_cast<size_t>(bitmap->width) * bitmap->height * 4
            : static_cast<size_t>(kThumbnailMaximumWidth) * height * 4;
        // Reserve room for pending results so evicted rows do not decode in a loop.
        if (i >= visible_rows && (nearby.size() >= kThumbnailCacheCount ||
            reserved + cost > kThumbnailCacheBytes)) {
            break;
        }
        if (m_thumbnailRows.emplace(item.id, row).second) {
            reserved += cost;
            nearby.push_back(item.id);
            visible_count += i < visible_rows;
        }
    }
    m_historyRenderer.TrimImageThumbnails(nearby, visible_count, m_popupVisible);

    for (const auto id : nearby) {
        if (m_thumbnailRequests.size() >= kThumbnailInFlightCount) {
            break;
        }
        if (m_historyRenderer.ImageThumbnail(id) != nullptr || m_thumbnailRequests.contains(id)) {
            continue;
        }
        const auto &item = m_items[m_thumbnailRows.at(id).item_index];
        const ThumbnailVersion version{item.copied_at, item.copy_count};
        const auto request = ++m_nextThumbnailRequest;
        const auto generation = m_thumbnailGeneration;
        m_thumbnailRequests.emplace(id, request);
        const auto current_item = [this, id, request, generation, version, dpi, height]() -> const ClipboardItem * {
            const auto pending = m_thumbnailRequests.find(id);
            const auto row = m_thumbnailRows.find(id);
            if (m_exiting || m_loadingList || m_hWnd == nullptr || !IsWindow() ||
                generation != m_thumbnailGeneration || height != m_thumbnailHeight ||
                dpi != UiFont::DpiForWindow(m_hWnd) || pending == m_thumbnailRequests.end() ||
                pending->second != request || row == m_thumbnailRows.end() ||
                row->second.item_index >= m_items.size()) {
                return nullptr;
            }
            const auto &candidate = m_items[row->second.item_index];
            return candidate.id == id && candidate.has_image && !candidate.has_files &&
                version == ThumbnailVersion{candidate.copied_at, candidate.copy_count} ? &candidate : nullptr;
        };
        const auto finish = [this, id, request](bool failed) {
            const auto pending = m_thumbnailRequests.find(id);
            if (pending == m_thumbnailRequests.end() || pending->second != request) {
                return;
            }
            m_thumbnailRequests.erase(pending);
            if (failed) {
                m_thumbnailFailures.insert(id);
            }
            ScheduleThumbnailViewport();
        };
        m_storage.GetItemAsync(id, PayloadMode::Preview,
            [this, id, generation, height, version, current_item, finish](std::optional<ClipboardItem> loaded, std::string) {
                if (current_item() == nullptr) {
                    finish(false);
                    return;
                }
                if (!loaded || loaded->id != id || !loaded->has_image || loaded->has_files ||
                    version != ThumbnailVersion{loaded->copied_at, loaded->copy_count}) {
                    finish(true);
                    return;
                }
                // Every request in this batch uses one worker generation. A newer
                // generation can clear queued jobs only after their tokens are reset.
                m_thumbnailWorker.Submit(
                    ThumbnailWorker::Request{id, generation, std::move(*loaded), kThumbnailMaximumWidth, height},
                    [this, id, generation, height, current_item, finish](
                        sqlite3_int64 result_id, std::uint64_t result_generation, std::optional<PreviewBitmap> bitmap
                    ) {
                        const auto *candidate = current_item();
                        if (candidate == nullptr || result_id != id || result_generation != generation) {
                            finish(false);
                            return;
                        }
                        if (!bitmap || bitmap->handle == nullptr || bitmap->width <= 0 || bitmap->height <= 0 ||
                            bitmap->width > kThumbnailMaximumWidth || static_cast<UINT>(bitmap->height) > height) {
                            finish(true);
                            return;
                        }
                        m_historyRenderer.SetImageThumbnail(*candidate, std::move(*bitmap));
                        const auto &row = m_thumbnailRows.at(id);
                        RECT rect{};
                        if (row.list->GetItemData(row.row) == row.item_index &&
                            row.list->GetItemRect(row.row, &rect) != LB_ERR) {
                            row.list->InvalidateRect(&rect, FALSE);
                        }
                        finish(false);
                    }
                );
            });
    }
}

LRESULT MainWindow::OnThumbnailViewport(UINT, WPARAM, LPARAM, BOOL &handled) {
    handled = TRUE;
    m_thumbnailViewportPosted = false;
    LoadImageThumbnails();
    return 0;
}

void MainWindow::ApplyHistoryItems(
    std::wstring query,
    std::vector<ClipboardItem> items
) {
    if (m_hWnd == nullptr || !IsWindow()) {
        return;
    }
    try {
        const bool sameQuery = query == m_searchQuery;
        const sqlite3_int64 previous = sameQuery && !m_resetHistoryListOnOpen
            ? m_keyboardHandler.GetActiveItemId() : 0;
        const int previousIndex = m_keyboardHandler.GetActiveItemIndex();
        const bool previewOpen = IsPreviewVisible();
        KillTimer(AppConstants::Timer::kPreview);
        m_previewCandidateId = 0;
        m_keyboardHandler.ClearHistoryHover();

        m_loadingList = true;
        for (CListBox* list : {
                 &m_historyListControls.HistoryListWindow(),
                 &m_historyListControls.PinsListWindow()
             }) {
            if (list->m_hWnd == nullptr) {
                continue;
            }
            list->SetRedraw(FALSE);
        }
        m_historyListControls.ReplaceItems(std::move(items));
        m_searchQuery = std::move(query);
        m_historyRenderer.PrepareHistory(m_items);
        // ResetContent used to start selection from the first visible row.
        m_historyListControls.ResetScrollPositions();

        int selected = -1;
        for (size_t index = 0; index < m_items.size(); ++index) {
            const auto& item = m_items[index];
            CListBox& list = item.pinned
                ? m_historyListControls.PinsListWindow()
                : m_historyListControls.HistoryListWindow();
            if (list.m_hWnd == nullptr) {
                continue;
            }
            if (item.id == previous) {
                selected = static_cast<int>(index);
            }
        }

        if (selected < 0 && !m_items.empty()) {
            if (previous != 0 && sameQuery) {
                selected = std::clamp(previousIndex, 0, static_cast<int>(m_items.size()) - 1);
            } else {
                selected = 0;
                if (m_searchQuery.empty()) {
                    const auto it = std::find_if(
                        m_items.begin(),
                        m_items.end(),
                        [](const auto& item) { return !item.pinned; }
                    );
                    if (it != m_items.end()) {
                        selected = static_cast<int>(it - m_items.begin());
                    }
                }
            }
        }
        if (selected >= 0) {
            m_keyboardHandler.SetActiveHistoryItem(
                selected,
                m_items,
                m_historyListControls.HistoryListWindow(),
                m_historyListControls.PinsListWindow()
            );
        }

        m_loadingList = false;
        for (CListBox* list : {
                 &m_historyListControls.HistoryListWindow(),
                 &m_historyListControls.PinsListWindow()
             }) {
            if (list->m_hWnd != nullptr) {
                list->SetRedraw(TRUE);
            }
        }
        ApplyHistoryVisibility();
        if (m_resetHistoryListOnOpen) {
            m_historyListControls.ResetScrollPositions();
            m_resetHistoryListOnOpen = false;
        }
        m_thumbnailFailures.clear();
        LoadImageThumbnails();
        if (previewOpen && m_keyboardHandler.GetActiveItemId()) {
            ShowPreviewForItem(m_keyboardHandler.GetActiveItemId());
        } else if (!m_keyboardHandler.GetActiveItemId()) {
            HidePreview();
        }
    } catch (const std::exception& error) {
        m_loadingList = false;
        for (CListBox* list : {
                 &m_historyListControls.HistoryListWindow(),
                 &m_historyListControls.PinsListWindow()
             }) {
            if (list->m_hWnd != nullptr) {
                list->SetRedraw(TRUE);
            }
        }
        OutputDebugStringA(error.what());
    }
}

void MainWindow::SchedulePreviewForItem(sqlite3_int64 item_id) {
    const bool preview_requested = IsPreviewVisible() || m_previewCandidateId != 0;
    KillTimer(AppConstants::Timer::kPreview);
    if (!m_popupVisible || m_previewSuppressed || item_id == 0) {
        m_previewCandidateId = 0;
        return;
    }
    if (preview_requested) {
        if (m_previewItemId != item_id || m_previewCandidateId != item_id) {
            ShowPreviewForItem(item_id);
        }
        return;
    }
    if (!m_settings.open_preview_automatically) {
        return;
    }
    m_previewCandidateId = item_id;
    ::SetTimer(m_hWnd, AppConstants::Timer::kPreview, static_cast<UINT>(m_settings.preview_delay), nullptr);
}

bool MainWindow::EnsurePreviewWindow() {
    if (m_previewWindow.m_hWnd != nullptr && ::IsWindow(m_previewWindow.m_hWnd)) {
        return true;
    }
    return m_previewWindow.Initialize(m_hWnd);
}

bool MainWindow::IsPreviewVisible() const noexcept {
    return m_previewWindow.IsVisible();
}

void MainWindow::RepositionPreviewWindow() {
    if (IsPreviewVisible()) {
        m_previewWindow.PositionNextToOwner(m_hWnd, false);
    }
}

void MainWindow::ShowPreviewForItem(sqlite3_int64 item_id) {
    if (item_id <= 0) {
        HidePreview();
        return;
    }
    if (!EnsurePreviewWindow()) {
        HidePreview();
        return;
    }
    KillTimer(AppConstants::Timer::kPreview);
    const std::uint64_t generation = ++m_previewGeneration;
    const bool preview_was_visible = IsPreviewVisible();
    m_previewCandidateId = item_id;
    UINT maximum_width = 0;
    UINT maximum_height = 0;
    m_previewWindow.GetImageSize(maximum_width, maximum_height);
    if (!m_previewWorker.Request(
            item_id,
            generation,
            maximum_width,
            maximum_height,
            [this](std::shared_ptr<PreviewResult> result) {
                if (m_exiting || result == nullptr ||
                    result->generation != m_previewGeneration ||
                    result->item_id != m_keyboardHandler.GetActiveItemId() ||
                    !m_popupVisible || m_previewSuppressed) {
                    return;
                }
                if (!result->error.empty()) {
                    ShowRuntimeError(
                        m_hWnd,
                        result->error,
                        IDS_MAIN_PREVIEW_LOAD_ERROR_TITLE,
                        IDS_MAIN_PREVIEW_LOAD_ERROR
                    );
                    HidePreview();
                    return;
                }
                if (!result->displayed || !result->item.has_value()) {
                    HidePreview();
                    return;
                }
                if (!EnsurePreviewWindow()) {
                    HidePreview();
                    return;
                }
                m_previewWindow.SetItem(
                    *result->item,
                    std::move(result->text),
                    std::move(result->bitmap)
                );
                m_previewWindow.PositionNextToOwner(m_hWnd, true);
                m_previewItemId = result->item_id;
                m_previewCandidateId = 0;
            }
        )) {
        m_previewCandidateId = 0;
        if (!preview_was_visible) {
            HidePreview();
        }
    }
}

void MainWindow::ShowPreviewForCandidate() {
    if (m_popupVisible && m_previewCandidateId &&
        m_previewCandidateId == m_keyboardHandler.GetActiveItemId() && !m_previewSuppressed) {
        ShowPreviewForItem(m_previewCandidateId);
    }
}

void MainWindow::ShowPreviewForSelection() {
    const int selected = SelectedHistoryIndex();
    if (selected < 0) {
        HidePreview();
        return;
    }
    m_keyboardHandler.SetActiveHistoryItem(
        selected,
        m_items,
        m_historyListControls.HistoryListWindow(),
        m_historyListControls.PinsListWindow()
    );
    ShowPreviewForItem(m_keyboardHandler.GetActiveItemId());
}

void MainWindow::HidePreview() {
    KillTimer(AppConstants::Timer::kPreview);
    ++m_previewGeneration;
    m_previewCandidateId = 0;
    m_previewItemId = 0;
    m_previewWindow.Hide();
}

void MainWindow::TogglePreview() {
    if (IsPreviewVisible()) {
        m_previewSuppressed = true;
        HidePreview();
    } else {
        m_previewSuppressed = false;
        ShowPreviewForSelection();
    }
}

void MainWindow::PasteItem(int index) {
    if (m_loadingList || m_pasteInProgress ||
        index < 0 || static_cast<size_t>(index) >= m_items.size()) {
        return;
    }
    HWND target = m_pasteController.GetTargetWindow();
    HWND target_focus = m_pasteController.GetTargetFocusWindow();
    if (!::IsWindow(target)) {
        m_pasteController.CaptureTargetWindow();
        target = m_pasteController.GetTargetWindow();
        target_focus = m_pasteController.GetTargetFocusWindow();
    }
    if (!::IsWindow(target)) {
        ShowRuntimeError(
            m_hWnd,
            {},
            IDS_MAIN_PASTE_ERROR_TITLE,
            IDS_MAIN_PASTE_ERROR
        );
        return;
    }
    const sqlite3_int64 id = m_items[static_cast<size_t>(index)].id;
    const auto [paste, plain] = ResolvePasteAction(
        m_settings.paste_by_default,
        m_settings.remove_formatting_by_default,
        (GetKeyState(VK_CONTROL) & 0x8000) != 0,
        (GetKeyState(VK_MENU) & 0x8000) != 0,
        (GetKeyState(VK_SHIFT) & 0x8000) != 0
    );
    m_pasteInProgress = true;
    try {
        m_storage.GetItemAsync(
            id,
            PayloadMode::Full,
            [this, id, target, target_focus, paste, plain](
                std::optional<ClipboardItem> item,
                std::string error
            ) mutable {
                if (m_exiting || m_hWnd == nullptr || !IsWindow()) {
                    m_pasteInProgress = false;
                    return;
                }
                bool success = error.empty() && item.has_value();
                if (!success) {
                    m_pasteInProgress = false;
                    ShowRuntimeError(
                        m_hWnd,
                        error,
                        IDS_MAIN_PASTE_ERROR_TITLE,
                        IDS_MAIN_PASTE_ERROR
                    );
                    return;
                }
                try {
                    m_storage.MarkCopied(id);
                } catch (const std::exception &exception) {
                    m_pasteInProgress = false;
                    ShowRuntimeError(
                        m_hWnd,
                        exception.what(),
                        IDS_MAIN_PASTE_ERROR_TITLE,
                        IDS_MAIN_PASTE_ERROR
                    );
                    return;
                } catch (...) {
                    m_pasteInProgress = false;
                    ShowRuntimeError(
                        m_hWnd,
                        {},
                        IDS_MAIN_PASTE_ERROR_TITLE,
                        IDS_MAIN_PASTE_ERROR
                    );
                    return;
                }

                // Focus the target before mutating the clipboard (H-09), then paste.
                HideMainWindow();
                const auto focus_result = m_pasteController.RestoreTargetFocusAndPaste(
                    target,
                    target_focus,
                    false
                );
                if (paste && focus_result == PasteController::PasteResult::Failed) {
                    m_pasteInProgress = false;
                    ShowRuntimeError(
                        m_hWnd,
                        {},
                        IDS_MAIN_PASTE_ERROR_TITLE,
                        IDS_MAIN_PASTE_ERROR
                    );
                    RequestUiUpdate(AppConstants::UiUpdate::kHistory);
                    return;
                }
                if (!m_applicationController.WriteClipboardItem(*item, plain)) {
                    m_pasteInProgress = false;
                    ShowRuntimeError(
                        m_hWnd,
                        {},
                        IDS_MAIN_PASTE_ERROR_TITLE,
                        IDS_MAIN_PASTE_ERROR
                    );
                    RequestUiUpdate(AppConstants::UiUpdate::kHistory);
                    return;
                }
                if (!paste) {
                    m_pasteInProgress = false;
                    RequestUiUpdate(AppConstants::UiUpdate::kHistory);
                    return;
                }
                const auto paste_result = m_pasteController.RestoreTargetFocusAndPaste(
                    target,
                    target_focus,
                    true
                );
                if (paste_result == PasteController::PasteResult::Failed) {
                    m_pasteInProgress = false;
                    ShowRuntimeError(
                        m_hWnd,
                        {},
                        IDS_MAIN_PASTE_ERROR_TITLE,
                        IDS_MAIN_PASTE_ERROR
                    );
                    RequestUiUpdate(AppConstants::UiUpdate::kHistory);
                    return;
                }
                if (paste_result != PasteController::PasteResult::Deferred) {
                    m_pasteInProgress = false;
                }
                RequestUiUpdate(AppConstants::UiUpdate::kHistory);
            }
        );
    } catch (const std::exception &exception) {
        m_pasteInProgress = false;
        ShowRuntimeError(
            m_hWnd,
            exception.what(),
            IDS_MAIN_PASTE_ERROR_TITLE,
            IDS_MAIN_PASTE_ERROR
        );
    } catch (...) {
        m_pasteInProgress = false;
        ShowRuntimeError(
            m_hWnd,
            {},
            IDS_MAIN_PASTE_ERROR_TITLE,
            IDS_MAIN_PASTE_ERROR
        );
    }
}

void MainWindow::PasteSelectedItem() {
    const int selected = SelectedHistoryIndex();
    if (selected >= 0) {
        PasteItem(selected);
    }
}

void MainWindow::ToggleSelectedPin() {
    const int index = SelectedHistoryIndex();
    if (index < 0) {
        return;
    }
    const ClipboardItem item = m_items[static_cast<size_t>(index)];
    try {
        if (item.pinned) {
            m_storage.TogglePin(item.id, {}, false);
        } else {
            const std::wstring key = PinKeyPolicy::Next(m_storage.GetPinnedItems(), m_settings);
            if (key.empty()) {
                ::MessageBoxW(
                    m_hWnd,
                    Localization::Text(IDS_MAIN_NO_PIN_HOTKEY).c_str(),
                    Localization::Text(IDS_PREVIEW_PIN).c_str(),
                    MB_OK
                );
                return;
            }
            m_storage.TogglePin(item.id, key, true);
        }
        RequestUiUpdate(AppConstants::UiUpdate::kHistory);
    } catch (const std::exception &error) {
        ShowRuntimeError(
            m_hWnd,
            error.what(),
            IDS_MAIN_PIN_ERROR_TITLE,
            IDS_MAIN_PIN_ERROR
        );
    } catch (...) {
        ShowRuntimeError(
            m_hWnd,
            {},
            IDS_MAIN_PIN_ERROR_TITLE,
            IDS_MAIN_PIN_ERROR
        );
    }
}

void MainWindow::DeleteSelectedItem() {
    const int index = SelectedHistoryIndex();
    if (index < 0) {
        return;
    }
    const sqlite3_int64 item_id = m_items[static_cast<size_t>(index)].id;
    try {
        m_storage.DeleteItem(item_id);
        RequestUiUpdate(AppConstants::UiUpdate::kHistory);
    } catch (const std::exception &error) {
        ShowRuntimeError(
            m_hWnd,
            error.what(),
            IDS_MAIN_DELETE_ERROR_TITLE,
            IDS_MAIN_DELETE_ERROR
        );
    } catch (...) {
        ShowRuntimeError(
            m_hWnd,
            {},
            IDS_MAIN_DELETE_ERROR_TITLE,
            IDS_MAIN_DELETE_ERROR
        );
    }
}

void MainWindow::ClearHistory(bool all) {
    if (m_exiting || m_modalShowing) {
        return;
    }
    const HWND owner = DialogOwner();
    const bool suppress = m_suppressClearAlert;
    bool remember = false;
    if (!suppress) {
        m_modalShowing = true;
        TASKDIALOGCONFIG config{sizeof(config)};
        config.hwndParent = owner;
        config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.dwCommonButtons = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON;
        config.nDefaultButton = IDNO;
        const std::wstring clear_title = Localization::Text(IDS_MAIN_CLEAR_HISTORY_TITLE);
        const std::wstring clear_instruction = Localization::Text(
            all ? IDS_MAIN_CLEAR_ALL_HISTORY_PROMPT : IDS_MAIN_CLEAR_HISTORY_PROMPT
        );
        const std::wstring clear_content = Localization::Text(
            m_settings.clear_system_clipboard
                ? IDS_MAIN_CLEAR_UNDOABLE_WITH_CLIPBOARD
                : IDS_MAIN_CLEAR_UNDOABLE
        );
        const std::wstring clear_verification = Localization::Text(IDS_MAIN_DONT_ASK_AGAIN);
        config.pszWindowTitle = clear_title.c_str();
        config.pszMainInstruction = clear_instruction.c_str();
        config.pszContent = clear_content.c_str();
        config.pszVerificationText = clear_verification.c_str();
        int button = IDNO; BOOL checked = FALSE;
        const HRESULT result = TaskDialogIndirect(&config, &button, nullptr, &checked);
        if (FAILED(result)) {
            button = ::MessageBoxW(owner, config.pszMainInstruction, config.pszWindowTitle,
                MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING);
        }
        m_modalShowing = false;
        if (m_exiting || button != IDYES) return;
        remember = checked != FALSE;
        if (remember) {
            m_suppressClearAlert = true;
        }
    }
    const bool clear_clipboard = m_settings.clear_system_clipboard;
    try {
        if (remember) {
            m_storage.SaveSuppressClearAlert(true);
        }
        if (all) {
            m_storage.DeleteAll();
        } else {
            m_storage.DeleteUnpinned();
        }
        if (remember) {
            m_suppressClearAlert = true;
        }
    } catch (const std::exception &error) {
        if (remember) m_suppressClearAlert = false;
        ShowRuntimeError(
            owner,
            error.what(),
            IDS_MAIN_CLEAR_ERROR_TITLE,
            IDS_MAIN_CLEAR_ERROR
        );
        return;
    } catch (...) {
        if (remember) m_suppressClearAlert = false;
        ShowRuntimeError(
            owner,
            {},
            IDS_MAIN_CLEAR_ERROR_TITLE,
            IDS_MAIN_CLEAR_ERROR
        );
        return;
    }
    ResetImageThumbnails();
    if (clear_clipboard && !m_applicationController.ClearClipboard()) {
        ShowRuntimeError(
            owner,
            {},
            IDS_MAIN_CLEAR_CLIPBOARD_ERROR_TITLE,
            IDS_MAIN_CLEAR_CLIPBOARD_ERROR
        );
    }
    if (m_dialogInitialized) {
        m_search.SetWindowText(L"");
    }
    RequestUiUpdate(AppConstants::UiUpdate::kHistory | AppConstants::UiUpdate::kLayout);
}

void MainWindow::OpenAbout() {
    m_modalShowing = true;
    const std::wstring about = Localization::Format(
        IDS_MAIN_ABOUT_BODY,
        {AppConstants::kAppVersion}
    );
    const std::wstring caption = Localization::Text(IDS_MAIN_ABOUT_TITLE);
    MessageBoxW(about.c_str(), caption.c_str(), MB_OK | MB_ICONINFORMATION);
    m_modalShowing = false;
}

void MainWindow::OpenSettings() {
    if (m_exiting) {
        return;
    }
    HideMainWindow();
    if (m_settingsWindow == nullptr) {
        m_settingsWindow = std::make_unique<SettingsWindow>(
            m_storage,
            DialogOwner(),
            m_settings,
            m_ignoredLists,
            [this](const AppSettings &settings, std::uint32_t updates) {
                OnSettingsChanged(settings, updates);
            },
            [this]() {
                return StartUpdateCheck(UpdateCheckMode::Manual);
            }
        );
    } else {
        m_settingsWindow->SetStateSnapshot(m_settings, m_ignoredLists);
    }
    if (!m_settingsWindow->CreateOrShow()) {
        const std::wstring message = Localization::Text(IDS_MAIN_OPEN_SETTINGS_ERROR);
        const std::wstring title = Localization::Text(IDS_MAIN_SETTINGS);
        ::MessageBoxW(DialogOwner(), message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
    } else {
        m_settingsWindow->SetUpdateCheckBusy(m_applicationController.IsUpdateChecking());
    }
}

bool MainWindow::StartUpdateCheck(UpdateCheckMode mode) {
    if (!m_applicationController.StartUpdateCheck(mode)) {
        return false;
    }
    if (m_settingsWindow != nullptr) {
        m_settingsWindow->SetUpdateCheckBusy(true);
    }
    return true;
}

void MainWindow::HandleUpdateCheckResult(const UpdateCheckResult &result) {
    if (m_exiting) {
        return;
    }
    if (m_settingsWindow != nullptr) {
        m_settingsWindow->SetUpdateCheckBusy(false);
    }
    HWND owner = DialogOwner();
    if (m_settingsWindow != nullptr && m_settingsWindow->IsOpen()) {
        owner = m_settingsWindow->Window();
    }

    if (!result.succeeded) {
        if (result.mode == UpdateCheckMode::Manual) {
            std::wstring message = Localization::Text(IDS_MAIN_UPDATE_FAILED);
            message += Localization::Text(IDS_MAIN_TRY_AGAIN);
            const std::wstring title = Localization::Text(IDS_MAIN_UPDATE_CHECK_TITLE);
            ::MessageBoxW(owner, message.c_str(), title.c_str(), MB_OK | MB_ICONWARNING);
        } else if (!result.error.empty()) {
            ::OutputDebugStringW((L"Update check failed: " + result.error + L"\n").c_str());
        }
        return;
    }

    if (!result.update_available) {
        if (result.mode == UpdateCheckMode::Manual) {
            const std::wstring message = Localization::Format(
                IDS_MAIN_LATEST_VERSION,
                {DisplayVersion(result.current_version)}
            );
            const std::wstring title = Localization::Text(IDS_MAIN_UPDATE_CHECK_TITLE);
            ::MessageBoxW(owner, message.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
        }
        return;
    }

    const std::wstring message = Localization::Format(
        IDS_MAIN_NEW_VERSION,
        {DisplayVersion(result.latest_version), DisplayVersion(result.current_version)}
    );
    const std::wstring title = Localization::Text(IDS_MAIN_UPDATE_CHECK_TITLE);
    if (::MessageBoxW(owner, message.c_str(), title.c_str(), MB_YESNO | MB_ICONINFORMATION) == IDYES &&
        !m_exiting &&
        !OpenReleasePage(owner, result.release_url)) {
        const std::wstring error = Localization::Text(IDS_MAIN_OPEN_UPDATE_ERROR);
        ::MessageBoxW(
            owner,
            error.c_str(),
            title.c_str(),
            MB_OK | MB_ICONERROR
        );
    }
}

void MainWindow::ExitApplication(ExitReason reason) {
    if (m_exiting) {
        return;
    }
    m_exiting = true;
    if (reason == ExitReason::User && m_settings.clear_on_quit) {
        try {
            m_storage.DeleteUnpinned();
        } catch (...) {
        }
    }
    if (reason == ExitReason::User &&
        m_settings.clear_on_quit &&
        m_settings.clear_system_clipboard) {
        m_applicationController.ClearClipboard();
    }
    Shutdown();
    PostQuitMessage(0);
}

void MainWindow::ExitForInstaller() {
    ExitApplication(ExitReason::Installer);
}

void MainWindow::SaveWindowGeometry(bool resized) {
    RECT rect{};
    if (!GetWindowRect(&rect)) {
        return;
    }

    const bool persist_popup_position = m_activePopupPosition != PopupPosition::StatusItem;
    if (persist_popup_position) {
        m_settings.popup_x = rect.left;
        m_settings.popup_y = rect.top;
    }

    if (resized) {
        const UINT dpi = UiFont::DpiForWindow(m_hWnd);
        m_settings.logical_window_width = std::clamp(
            MulDiv(
                static_cast<int>(rect.right - rect.left),
                USER_DEFAULT_SCREEN_DPI,
                static_cast<int>(dpi)
            ),
            AppConstants::UI::kMinimumPopupWidth,
            AppConstants::UI::kMaximumPopupWidth
        );
        m_settings.logical_window_height = std::clamp(
            MulDiv(
                static_cast<int>(rect.bottom - rect.top),
                USER_DEFAULT_SCREEN_DPI,
                static_cast<int>(dpi)
            ),
            AppConstants::UI::kMinimumPopupHeight,
            AppConstants::UI::kMaximumPopupHeight
        );
    }

    PersistSettings();
}

void MainWindow::HideMainWindow() {
    if (!m_popupVisible) {
        return;
    }
    UninstallPopupDismissHooks();
    SaveWindowGeometry();
    m_popupVisible = false;
    HidePreview();
    ShowWindow(SW_HIDE);
    ScheduleThumbnailViewport();
}

void MainWindow::DismissPopup() {
    if (!m_popupVisible) {
        return;
    }
    // Hiding a topmost popup lets Windows activate that thread's previous
    // window, which can be an older one than the window in front when we opened.
    const HWND target = m_pasteController.GetTargetWindow();
    const HWND focus = m_pasteController.GetTargetFocusWindow();
    const bool restore = ::IsWindow(target) != FALSE;
    if (restore) {
        m_pasteController.RestoreTargetFocusAndPaste(target, focus, false);
    }
    HideMainWindow();
    if (restore && ::GetForegroundWindow() != target &&
        ::GetAncestor(::GetForegroundWindow(), GA_ROOT) != target) {
        m_pasteController.RestoreTargetFocusAndPaste(target, focus, false);
    }
}

int MainWindow::SelectedHistoryIndex() const {
    return m_keyboardHandler.GetActiveFooter() < 0 ? m_keyboardHandler.GetActiveItemIndex() : -1;
}

void MainWindow::ScheduleSearchFromCurrentEdit() {
    // Invalidate outstanding results and queue a search as soon as the edit changes.
    ++m_historyGeneration;
    RequestUiUpdate(AppConstants::UiUpdate::kHistory | AppConstants::UiUpdate::kLayout);
}

void MainWindow::UpdateTrayIcon() {
    if (!m_settings.show_in_status_bar) {
        RemoveTrayIcon();
        return;
    }
    if (!m_trayIcon.IsAdded()) {
        AddTrayIcon();
        return;
    }
    m_trayIcon.UpdateIcon(m_settings.menu_icon);
}

void MainWindow::ShowTrayMenu() {
    if (m_exiting || m_trayMenuShowing) {
        return;
    }
    UniqueMenu menu(::CreatePopupMenu());
    if (!menu) {
        return;
    }
    m_trayMenuShowing = true;
    const std::wstring open_text = Localization::Text(IDS_TRAY_OPEN);
    const std::wstring settings_text = Localization::Text(IDS_TRAY_SETTINGS);
    const std::wstring clear_text = Localization::Text(IDS_TRAY_CLEAR);
    const std::wstring pause_text = Localization::Text(IDS_TRAY_PAUSE);
    const std::wstring exit_text = Localization::Text(IDS_TRAY_EXIT);
    AppendMenuW(menu.Get(), MF_STRING, kTrayCommandShow, open_text.c_str());
    AppendMenuW(menu.Get(), MF_STRING, kTrayCommandSettings, settings_text.c_str());
    AppendMenuW(menu.Get(), MF_STRING, kTrayCommandClear, clear_text.c_str());
    AppendMenuW(
        menu.Get(),
        MF_STRING | (m_settings.ignore_events ? MF_CHECKED : MF_UNCHECKED),
        kTrayCommandIgnore,
        pause_text.c_str()
    );
    AppendMenuW(menu.Get(), MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu.Get(), MF_STRING, kTrayCommandExit, exit_text.c_str());
    POINT cursor{};
    GetCursorPos(&cursor);
    const HWND owner = m_backgroundWindow.m_hWnd;
    ::SetForegroundWindow(owner);
    const UINT command = ::TrackPopupMenu(menu.Get(), TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_RETURNCMD,
        cursor.x, cursor.y, 0, owner, nullptr);
    m_trayMenuShowing = false;
    if (!m_exiting) {
        ::PostMessageW(owner, WM_NULL, 0, 0);
        if (command != 0) {
            ::SendMessageW(owner, WM_COMMAND, MAKEWPARAM(command, 0), 0);
        }
    }
}

void MainWindow::RemoveTrayIcon() {
    m_trayIcon.Remove();
}

void MainWindow::RequestUiUpdate(std::uint32_t updateMask) {
    const HWND background = m_backgroundWindow.m_hWnd;
    if (updateMask == 0 || m_exiting || background == nullptr) {
        return;
    }
    m_pendingUpdates |= updateMask;
    if (m_updateMessagePosted) {
        return;
    }
    m_updateMessagePosted = ::PostMessageW(background, AppConstants::kUiUpdateMessage, 0, 0) != FALSE;
}

void MainWindow::ApplyPendingState() {
    std::uint32_t updates = m_pendingUpdates;
    m_pendingUpdates = 0;
    m_updateMessagePosted = false;
    if (updates == 0) {
        return;
    }

    if (m_popupVisible && (updates & AppConstants::UiUpdate::kHistory) != 0) {
        RefreshHistory(m_search.m_hWnd != nullptr ? ReadWindowText(m_search) : m_searchQuery);
    }
    // Rebuilding either history list can change the pinned/history section
    // counts, so its geometry must be recalculated together with the data.
    if (m_dialogInitialized && (updates & (AppConstants::UiUpdate::kHistory | AppConstants::UiUpdate::kLayout)) != 0) {
        ApplyHistoryVisibility();
    }
    if ((updates & AppConstants::UiUpdate::kTray) != 0) {
        UpdateTrayIcon();
    }
    if (m_dialogInitialized && (updates & AppConstants::UiUpdate::kFooter) != 0) {
        UpdateFooterControls();
        RedrawFooterButtons();
    }
}

std::uint32_t MainWindow::ApplySettings(
    const AppSettings &settings,
    std::uint32_t requestedUpdates
) {
    const AppSettings previous = m_settings;
    m_settings = settings;

    std::uint32_t updates = requestedUpdates &
        (AppConstants::UiUpdate::kHistory |
         AppConstants::UiUpdate::kLayout |
         AppConstants::UiUpdate::kTray |
         AppConstants::UiUpdate::kFooter);

    const bool previousChanged = previous.image_max_height != m_settings.image_max_height;
    if (previousChanged) {
        ResetImageThumbnails();
        m_historyListControls.SetImageMaxHeight(m_settings.image_max_height);
        ScheduleThumbnailViewport();
    }

    const bool previewTipChanged = !SameHotKey(previous.preview_hotkey, m_settings.preview_hotkey);
    if (previewTipChanged && m_tooltips.m_hWnd != nullptr) {
        m_previewTip = Localization::Format(
            IDS_MAIN_PREVIEW_TOOLTIP,
            {HotKeyToText(m_settings.preview_hotkey)}
        );
        TOOLINFOW info{sizeof(info)};
        info.uFlags = TTF_IDISHWND;
        info.hwnd = m_hWnd;
        info.uId = reinterpret_cast<UINT_PTR>(m_previewToggle.m_hWnd);
        info.lpszText = m_previewTip.data();
        m_tooltips.UpdateTipText(&info);
    }
    if (m_popupVisible &&
        (previous.logical_window_width != m_settings.logical_window_width ||
         previous.logical_window_height != m_settings.logical_window_height)) {
        RECT rect{};
        if (GetWindowRect(&rect)) {
            const UINT dpi = UiFont::DpiForWindow(m_hWnd);
            SetWindowPos(HWND_TOPMOST, rect.left, rect.top,
                         PopupWidth(dpi), PopupHeight(dpi), SWP_NOACTIVATE);
        }
    }
    if (!m_isolated && (!SameHotKey(previous.open_hotkey, m_settings.open_hotkey) ||
        previous.show_in_status_bar != m_settings.show_in_status_bar)) {
        m_keyboardHandler.UninstallOpenHotkeyHook(AppConstants::HotKey::kOpenPopup);
        m_keyboardHandler.InstallOpenHotkeyHook(AppConstants::HotKey::kOpenPopup);
    }

    const bool historyChanged =
        previous.search_mode != m_settings.search_mode ||
        previous.sort_by != m_settings.sort_by ||
        previous.pin_to != m_settings.pin_to ||
        previous.history_size != m_settings.history_size ||
        previous.show_special_symbols != m_settings.show_special_symbols;
    const bool layoutChanged =
        previous.show_search != m_settings.show_search ||
        previous.search_visibility != m_settings.search_visibility ||
        previous.show_title != m_settings.show_title ||
        previous.show_footer != m_settings.show_footer ||
        previous.pin_to != m_settings.pin_to ||
        previous.logical_window_width != m_settings.logical_window_width ||
        previous.logical_window_height != m_settings.logical_window_height ||
        previous.show_application_icons != m_settings.show_application_icons ||
        previous.show_hex_color_swatch != m_settings.show_hex_color_swatch ||
        previous.highlight_match != m_settings.highlight_match;
    if (historyChanged) {
        updates |= AppConstants::UiUpdate::kHistory;
    }
    if (layoutChanged) {
        updates |= AppConstants::UiUpdate::kLayout;
    }
    if (previewTipChanged || previous.menu_icon != m_settings.menu_icon ||
        previous.show_in_status_bar != m_settings.show_in_status_bar) {
        updates |= AppConstants::UiUpdate::kTray;
    }
    if (!m_settings.show_search) {
        const bool searchHadText = m_dialogInitialized &&
            (!m_searchQuery.empty() || !ReadWindowText(m_search).empty());
        if (searchHadText) {
            m_search.SetWindowText(L"");
            m_searchQuery.clear();
            updates |= AppConstants::UiUpdate::kHistory;
        }
        updates |= AppConstants::UiUpdate::kLayout;
    }
    return updates;
}

void MainWindow::PersistSettings() {
    m_storage.SaveSettingsAsync(m_settings);
}

void MainWindow::SyncOpenSettingsWindow() {
    if (m_settingsWindow != nullptr &&
        m_settingsWindow->m_hWnd != nullptr &&
        m_settingsWindow->IsWindow()) {
        m_settingsWindow->SetSettingsSnapshot(m_settings);
    }
}

void MainWindow::SetIgnorePolicy(bool ignore_events, bool ignore_only_next) {
    m_settings.ignore_events = ignore_events;
    m_settings.ignore_only_next_event = ignore_only_next;
    PersistSettings();
    SyncOpenSettingsWindow();
    RequestUiUpdate(AppConstants::UiUpdate::kFooter | AppConstants::UiUpdate::kTray);
}

void MainWindow::ToggleIgnoreEvents() {
    const bool ignore = !m_settings.ignore_events;
    SetIgnorePolicy(ignore, ignore ? m_settings.ignore_only_next_event : false);
}

void MainWindow::OnSettingsChanged(const AppSettings &settings, std::uint32_t requestedUpdates) {
    const std::uint32_t updates = ApplySettings(settings, requestedUpdates);
    if ((requestedUpdates & AppConstants::UiUpdate::kIgnoreRules) != 0) {
        m_ignoredLists = m_storage.LoadIgnoreLists();
        m_applicationController.ReloadIgnoreLists(m_ignoredLists);
        if (m_settingsWindow != nullptr) {
            m_settingsWindow->SetStateSnapshot(m_settings, m_ignoredLists);
        }
    }
    RequestUiUpdate(updates);
}

bool MainWindow::EnsureDialog() {
    if (m_creatingDialog || m_exiting || !m_initialized) {
        return false;
    }
    if (m_dialogInitialized) {
        return true;
    }
    m_creatingDialog = true;
    Create(nullptr);
    if (!m_dialogInitialized || m_exiting) {
        if (m_hWnd != nullptr) {
            DestroyWindow();
        }
        if (!m_exiting) {
            const std::wstring message = m_initializationError.empty()
                ? Localization::Text(IDS_INIT_INCOMPLETE_ERROR) : m_initializationError;
            const std::wstring title = Localization::Text(IDS_INIT_INSTANCE_TITLE);
            ::MessageBoxW(m_backgroundWindow.m_hWnd, message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
            ExitForInstaller();
        }
        m_creatingDialog = false;
        return false;
    }
    m_creatingDialog = false;
    return true;
}

bool MainWindow::InitializeHistoryControls() {
    if (!m_historyRenderer.Initialize(CWindow(m_hWnd))) {
        m_initializationError = Localization::Text(IDS_MAIN_INIT_FONT_ERROR);
        return false;
    }
    const UINT dpi = UiFont::DpiForWindow(m_hWnd);
    const int width = PopupWidth(dpi);
    const int height = PopupHeight(dpi);
    SetWindowPos(nullptr, 0, 0,
        width,
        height,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (!BindControls()) {
        if (m_initializationError.empty()) {
            m_initializationError = Localization::Text(IDS_MAIN_INIT_CONTROL_ERROR);
        }
        return false;
    }

    m_pasteController.SetOwner(m_hWnd);

    m_keyboardHandler.Initialize(
        m_hWnd,
        m_search,
        m_historyListControls.HistoryListWindow(),
        m_historyListControls.PinsListWindow(),
        FooterButtons()
    );
    m_keyboardHandler.SetCallbacks({
        .preview = [this](sqlite3_int64 item_id, bool) {
            SchedulePreviewForItem(item_id);
        },
        .paste = [this](int index) { PasteItem(index); },
        .search = [this]() {
            const auto query = ReadWindowText(m_search);
            if (query != m_searchQuery) {
                RequestUiUpdate(AppConstants::UiUpdate::kHistory);
            }
        },
        .toggle_pin = [this]() { ToggleSelectedPin(); },
        .delete_item = [this]() { DeleteSelectedItem(); },
        .toggle_preview = [this]() { TogglePreview(); },
        .clear_history = [this](bool all) { ClearHistory(all); },
        .open_settings = [this]() { OpenSettings(); },
        .exit = [this]() { ExitApplication(); },
        .hide_window = [this]() { DismissPopup(); },
    });

    if (m_exiting) {
        return false;
    }
    m_applicationController.AttachPopup(m_hWnd);
    return true;
}

LRESULT MainWindow::OnInitDialog(UINT, WPARAM, LPARAM, BOOL& handled) {
    handled = TRUE;
    m_dialogInitialized = (m_initialized || (m_isolated && Initialize())) && InitializeHistoryControls();
    return m_dialogInitialized ? TRUE : FALSE;
}

LRESULT MainWindow::OnSize(UINT, WPARAM, LPARAM, BOOL& handled) {
    handled = TRUE;
    LayoutHistoryControls();
    RepositionPreviewWindow();
    ScheduleThumbnailViewport();
    return 0;
}

LRESULT MainWindow::OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled) {
    handled = TRUE;
    ResetImageThumbnails();
    if (m_historyRenderer.UpdateFonts(HIWORD(wParam))) {
        ApplyHistoryFonts();
    }
    const auto* suggested = reinterpret_cast<const RECT*>(lParam);
    if (suggested != nullptr) {
        SetWindowPos(nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    LayoutHistoryControls();
    ScheduleThumbnailViewport();
    RedrawHistoryLists();
    RedrawFooterButtons();
    return 0;
}

LRESULT MainWindow::OnMove(UINT, WPARAM, LPARAM, BOOL& handled) {
    handled = TRUE;
    RepositionPreviewWindow();
    return 0;
}

LRESULT MainWindow::OnExitSizeMove(UINT, WPARAM, LPARAM, BOOL& handled) {
    handled = TRUE;
    SaveWindowGeometry(true);
    RepositionPreviewWindow();
    return 0;
}

LRESULT MainWindow::OnEnterSizeMove(UINT, WPARAM, LPARAM, BOOL& handled) {
    handled = TRUE;
    return 0;
}

LRESULT MainWindow::OnGetMinMaxInfo(UINT, WPARAM, LPARAM lParam, BOOL& handled) {
    auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
    if (info == nullptr) {
        handled = FALSE;
        return 0;
    }
    const UINT dpi = UiFont::DpiForWindow(m_hWnd);
    info->ptMinTrackSize.x = SearchHeaderLayout::Scale(
        AppConstants::UI::kMinimumPopupWidth, dpi);
    info->ptMinTrackSize.y = SearchHeaderLayout::Scale(
        AppConstants::UI::kMinimumPopupHeight, dpi);
    info->ptMaxTrackSize.x = SearchHeaderLayout::Scale(
        AppConstants::UI::kMaximumPopupWidth, dpi);
    info->ptMaxTrackSize.y = SearchHeaderLayout::Scale(
        AppConstants::UI::kMaximumPopupHeight, dpi);
    handled = TRUE;
    return 0;
}

LRESULT MainWindow::OnNcHitTest(UINT, WPARAM, LPARAM lParam, BOOL& handled) {
    RECT rect{};
    if (!GetWindowRect(&rect)) {
        handled = FALSE;
        return 0;
    }

    const POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    POINT clientPoint = point;
    ScreenToClient(&clientPoint);
    if (IsSearchClearHit(clientPoint)) {
        handled = TRUE;
        return HTCLIENT;
    }

    const int resize_border = MulDiv(kResizeBorder, UiFont::DpiForWindow(m_hWnd), 96);
    const bool left = point.x < rect.left + resize_border;
    const bool right = point.x >= rect.right - resize_border;
    const bool top = point.y < rect.top + resize_border;
    const bool bottom = point.y >= rect.bottom - resize_border;

    handled = TRUE;
    if (top && left) return HTTOPLEFT;
    if (top && right) return HTTOPRIGHT;
    if (bottom && left) return HTBOTTOMLEFT;
    if (bottom && right) return HTBOTTOMRIGHT;
    if (left) return HTLEFT;
    if (right) return HTRIGHT;
    if (top) return HTTOP;
    if (bottom) return HTBOTTOM;
    return HTCAPTION;
}

LRESULT MainWindow::OnLButtonDown(UINT, WPARAM, LPARAM lParam, BOOL& handled) {
    const POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    if (!IsSearchClearHit(point)) {
        handled = FALSE;
        return 0;
    }
    handled = TRUE;
    m_searchClearPressed = true;
    ::SetCapture(m_hWnd);
    return 0;
}

LRESULT MainWindow::OnLButtonUp(UINT, WPARAM, LPARAM lParam, BOOL& handled) {
    if (!m_searchClearPressed) {
        handled = FALSE;
        return 0;
    }
    handled = TRUE;
    const POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    const bool activate = IsSearchClearHit(point);
    m_searchClearPressed = false;
    if (::GetCapture() == m_hWnd) {
        ::ReleaseCapture();
    }
    if (activate) {
        ClearSearch();
    }
    return 0;
}

LRESULT MainWindow::OnCaptureChanged(UINT, WPARAM, LPARAM, BOOL& handled) {
    m_searchClearPressed = false;
    handled = TRUE;
    return 0;
}

LRESULT MainWindow::OnSetCursor(UINT, WPARAM, LPARAM lParam, BOOL& handled) {
    if (LOWORD(lParam) == HTCLIENT) {
        POINT point{};
        if (::GetCursorPos(&point) && ScreenToClient(&point) &&
            IsSearchClearHit(point)) {
            ::SetCursor(::LoadCursorW(nullptr, IDC_HAND));
            handled = TRUE;
            return TRUE;
        }
    }
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnPaint(UINT, WPARAM, LPARAM, BOOL&) {
    CPaintDC dc(m_hWnd);
    RECT client{};
    GetClientRect(&client);
    const bool showSearchClear = m_search.m_hWnd != nullptr &&
        !ReadWindowText(m_search).empty() && m_searchHeader.showSearch;
    m_historyRenderer.OnPaint(dc, client, m_pinSeparatorY, m_footerSeparatorY,
        m_searchHeader, showSearchClear);
    return 0;
}

LRESULT MainWindow::OnEraseBackground(UINT, WPARAM, LPARAM, BOOL&) {
    return 1;
}

LRESULT MainWindow::OnSearchEditColor(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled) {
    handled = reinterpret_cast<HWND>(lParam) == m_search.m_hWnd;
    if (!handled) return 0;
    HDC dc = reinterpret_cast<HDC>(wParam);
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
    return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
}

LRESULT MainWindow::OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL& handled) {
    auto* draw = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
    if (draw && draw->CtlType == ODT_BUTTON) {
        m_historyRenderer.DrawMenuButton(draw, m_keyboardHandler.GetActiveFooter(), FooterButtons());
        handled = TRUE;
        return 0;
    }
    if (draw && draw->CtlType == ODT_LISTBOX && !m_loadingList && m_popupVisible && !m_thumbnailViewportPosted) {
        const auto &history = m_historyListControls.HistoryListWindow();
        const auto &pins = m_historyListControls.PinsListWindow();
        if ((draw->hwndItem == history.m_hWnd && history.GetTopIndex() != m_thumbnailHistoryTop) ||
            (draw->hwndItem == pins.m_hWnd && pins.GetTopIndex() != m_thumbnailPinsTop)) {
            ScheduleThumbnailViewport();
        }
    }
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnPopupDismiss(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled) {
    handled = TRUE;
    if (!m_popupVisible || m_modalShowing || m_exiting || m_trayMenuShowing) {
        return 0;
    }
    const POINT point{
        static_cast<LONG>(static_cast<LONG_PTR>(wParam)),
        static_cast<LONG>(static_cast<LONG_PTR>(lParam))
    };
    if (IsPointInPopupUi(point)) {
        return 0;
    }
    // Padding around the icon can miss Shell_NotifyIconGetRect and still activate it.
    if (IsTrayPoint(point, kTrayReshowPadDip)) {
        m_outsideDismissPoint = point;
        m_outsideDismissTick = ::GetTickCount();
    } else {
        m_outsideDismissTick = 0;
    }
    // A click that already activated another window should keep that window.
    // Otherwise Windows would surface an older window from the same thread.
    const HWND foreground = ::GetForegroundWindow();
    if (foreground == nullptr || foreground == m_hWnd || IsOurWindow(foreground)) {
        DismissPopup();
    } else {
        HideMainWindow();
    }
    return 0;
}

LRESULT MainWindow::OnHistoryIcons(UINT, WPARAM, LPARAM, BOOL& handled) {
    handled = TRUE;
    if (!m_historyRenderer.ApplyLoadedIcons() || !m_popupVisible ||
        m_historyListControls.DeferListRefresh()) {
        return 0;
    }
    m_historyListControls.HistoryListWindow().Invalidate(FALSE);
    m_historyListControls.PinsListWindow().Invalidate(FALSE);
    return 0;
}

LRESULT MainWindow::OnClose(UINT, WPARAM, LPARAM, BOOL&) {
    if (!m_exiting) {
        DismissPopup();
    }
    return 0;
}

LRESULT MainWindow::OnCommand(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled) {
    const UINT command = LOWORD(wParam);
    const UINT notification = HIWORD(wParam);

    if (notification == BN_CLICKED &&
        (command == IDC_PREVIEW_PIN || command == IDC_PREVIEW_DELETE)) {
        handled = TRUE;
        const sqlite3_int64 item_id = static_cast<sqlite3_int64>(lParam);
        const auto item = std::find_if(m_items.begin(), m_items.end(), [item_id](const ClipboardItem &candidate) {
            return candidate.id == item_id;
        });
        if (item == m_items.end()) {
            return 0;
        }

        const auto item_index = static_cast<int>(std::distance(m_items.begin(), item));
        m_keyboardHandler.SetActiveHistoryItem(
            item_index,
            m_items,
            m_historyListControls.HistoryListWindow(),
            m_historyListControls.PinsListWindow()
        );
        if (command == IDC_PREVIEW_PIN) ToggleSelectedPin();
        else DeleteSelectedItem();
        return 0;
    }
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnSearchChanged(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    if (m_searchHeader.showSearch) {
        InvalidateRect(&m_searchHeader.searchClear, FALSE);
    }
    ScheduleSearchFromCurrentEdit();
    return 0;
}

LRESULT MainWindow::OnClearHistoryButton(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    ClearHistory((GetKeyState(VK_SHIFT) & 0x8000) != 0);
    return 0;
}

LRESULT MainWindow::OnSettingsButton(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    OpenSettings();
    return 0;
}

LRESULT MainWindow::OnAboutButton(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    OpenAbout();
    return 0;
}

LRESULT MainWindow::OnPreviewToggleButton(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    TogglePreview();
    m_keyboardHandler.FocusSearchOrPopup(m_search, m_hWnd, m_search.IsWindowVisible() != FALSE);
    return 0;
}

LRESULT MainWindow::OnExitButton(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    ExitApplication();
    return 0;
}

LRESULT MainWindow::OnTrayShowCommand(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    TogglePopup(PopupPosition::StatusItem);
    return 0;
}

LRESULT MainWindow::OnTraySettingsCommand(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    OpenSettings();
    return 0;
}

LRESULT MainWindow::OnTrayClearCommand(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    ClearHistory();
    return 0;
}

LRESULT MainWindow::OnTrayIgnoreCommand(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    ToggleIgnoreEvents();
    return 0;
}

LRESULT MainWindow::OnTrayExitCommand(WORD, WORD, HWND, BOOL& handled) {
    handled = TRUE;
    ExitApplication();
    return 0;
}

LRESULT MainWindow::OnTimer(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
    if (wParam == AppConstants::Timer::kPaste) {
        handled = TRUE;
        m_pasteController.OnPasteTimer();
        if (!m_pasteController.IsPastePending()) {
            m_pasteInProgress = false;
        }
        return 0;
    }
    if (wParam == AppConstants::Timer::kSearchResultCommit) {
        handled = TRUE;
        if (HasPendingKeyboardInput(m_search) &&
            ::SetTimer(m_hWnd, AppConstants::Timer::kSearchResultCommit,
                       USER_TIMER_MINIMUM, nullptr) != 0) {
            return 0;
        }
        ApplyDeferredHistoryResult();
        return 0;
    }
    if (wParam == AppConstants::Timer::kPreview) {
        handled = TRUE;
        KillTimer(AppConstants::Timer::kPreview);
        ShowPreviewForCandidate();
        return 0;
    }
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnHotKey(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
    if (wParam != AppConstants::HotKey::kOpenPopup) {
        handled = FALSE;
        return 0;
    }
    handled = TRUE;
    TogglePopup(m_settings.popup_position);
    return 0;
}

LRESULT MainWindow::OnOpenHotkeyMessage(UINT, WPARAM, LPARAM lParam, BOOL& handled) {
    handled = TRUE;
    if (m_exiting || m_creatingDialog || m_modalShowing || m_trayMenuShowing) {
        return 0;
    }
    // A second press only hides. Recapturing here would replace the window
    // that was in front when we opened.
    if (!m_popupVisible && lParam != 0) {
        m_pasteController.CaptureTargetWindow(reinterpret_cast<HWND>(lParam));
    }
    TogglePopup(m_settings.popup_position);
    return 0;
}

LRESULT MainWindow::OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
    RequestFooterUpdateForKeyMessage(WM_KEYDOWN, wParam);
    handled = !m_keyboardHandler.IsComposing(m_hWnd) &&
              m_keyboardHandler.HandlePopupKey(wParam, m_search, m_items);
    return 0;
}

LRESULT MainWindow::OnKeyUp(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
    RequestFooterUpdateForKeyMessage(WM_KEYUP, wParam);
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnChar(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
    handled = m_keyboardHandler.OnChar(wParam);
    if (handled) m_keyboardHandler.TypeToSearch(wParam, m_search);
    return 0;
}

LRESULT MainWindow::OnImeStart(UINT, WPARAM, LPARAM, BOOL& handled) {
    m_keyboardHandler.SetImeComposing(true);
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnImeEnd(UINT, WPARAM, LPARAM, BOOL& handled) {
    m_keyboardHandler.SetImeComposing(false);
    handled = FALSE;
    return 0;
}

LRESULT MainWindow::OnTrayIcon(UINT, WPARAM wParam, LPARAM lParam, BOOL&) {
    // NOTIFYICON_VERSION_4 packs icon id in HIWORD(lParam) and the event in
    // LOWORD(lParam); pre-v4 used wParam=id and lParam=mouse message (L-13).
    const UINT event = LOWORD(lParam);
    const UINT icon_id = HIWORD(lParam) != 0
        ? HIWORD(lParam)
        : static_cast<UINT>(wParam);
    if (icon_id != kTrayIconId && wParam != kTrayIconId) {
        return 0;
    }
    switch (event) {
    case NIN_SELECT:
    case NIN_KEYSELECT:
        // VERSION_4 also posts WM_LBUTTONUP / WM_LBUTTONDBLCLK for the same
        // click. Handling those as well toggles twice (show then hide).
        if ((::GetKeyState(VK_MENU) & 0x8000) != 0) {
            ToggleIgnoreEvents();
        } else if (event == NIN_SELECT && ConsumeDuplicateTrayOpen(wParam)) {
            // The outside-click hook already closed this gesture.
        } else {
            TogglePopup(PopupPosition::StatusItem);
        }
        break;
    case WM_CONTEXTMENU:
        m_pasteController.CaptureTargetWindow();
        ShowTrayMenu();
        break;
    default:
        break;
    }
    return 0;
}

LRESULT MainWindow::OnUiUpdate(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
    handled = TRUE;
    m_pendingUpdates |= static_cast<std::uint32_t>(wParam);
    ApplyPendingState();
    return 0;
}

LRESULT MainWindow::OnClipboardUpdate(UINT, WPARAM, LPARAM, BOOL &handled) {
    handled = TRUE;
    const bool previous_ignore_events = m_settings.ignore_events;
    const bool previous_ignore_only = m_settings.ignore_only_next_event;
    m_applicationController.HandleClipboardUpdate();
    if (previous_ignore_events != m_settings.ignore_events ||
        previous_ignore_only != m_settings.ignore_only_next_event) {
        SyncOpenSettingsWindow();
    }
    return 0;
}

LRESULT MainWindow::OnPreviewWorkerResult(UINT, WPARAM, LPARAM, BOOL &handled) {
    handled = TRUE;
    m_applicationController.DrainPreviewCallbacks();
    return 0;
}

LRESULT MainWindow::OnThumbnailWorkerResult(UINT, WPARAM, LPARAM, BOOL &handled) {
    handled = TRUE;
    m_applicationController.DrainThumbnailCallbacks();
    return 0;
}

LRESULT MainWindow::OnStorageWorkerResult(UINT, WPARAM, LPARAM, BOOL &handled) {
    handled = TRUE;
    m_applicationController.DrainStorageCallbacks();
    return 0;
}

LRESULT MainWindow::OnUpdateCheckerResult(UINT, WPARAM, LPARAM, BOOL &handled) {
    handled = TRUE;
    for (const auto &result : m_applicationController.TakeUpdateResults()) {
        HandleUpdateCheckResult(result);
    }
    return 0;
}

LRESULT MainWindow::OnDestroy(UINT, WPARAM, LPARAM, BOOL&) {
    m_dialogInitialized = false;
    m_popupVisible = false;
    m_outsideDismissTick = 0;
    UninstallPopupDismissHooks();
    KillTimer(AppConstants::Timer::kSearchResultCommit);
    m_deferredHistoryResult.reset();
    KillTimer(AppConstants::Timer::kPreview);
    m_pasteController.StopPasteTimer();
    if (m_previewWindow.m_hWnd != nullptr && ::IsWindow(m_previewWindow.m_hWnd)) {
        m_previewWindow.DestroyWindow();
    }
    m_historyListControls.Shutdown();
    const HFONT default_font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    for (const CWindow control : {CWindow(m_search),
             CWindow(m_historyListControls.HistoryListWindow()), CWindow(m_historyListControls.PinsListWindow()),
             CWindow(m_previewToggle), CWindow(m_footerClear), CWindow(m_footerSettings),
             CWindow(m_footerAbout), CWindow(m_footerExit)}) {
        if (::IsWindow(control)) {
            ::SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(default_font), FALSE);
        }
    }
    m_tooltips.Detach();
    m_pasteController.SetOwner(m_backgroundWindow.m_hWnd);
    m_historyRenderer.Shutdown();
    return 0;
}

bool MainWindow::AddTrayIcon() {
    if (!m_settings.show_in_status_bar) {
        RemoveTrayIcon();
        return true;
    }
    return m_trayIcon.Add(
        m_backgroundWindow.m_hWnd,
        kTrayIconId,
        AppConstants::kTrayIconMessage,
        Localization::Text(IDS_MAIN_TRAY_TOOLTIP),
        m_settings.menu_icon
    );
}

void MainWindow::ShowMainWindow() {
    ShowMainWindow(m_settings.popup_position);
}

void MainWindow::ShowMainWindow(PopupPosition popup_position) {
    if (m_creatingDialog || m_exiting || m_modalShowing || m_trayMenuShowing) {
        return;
    }
    // Capture before creating or activating any window, and preserve the target
    // saved by a hotkey or tray-menu callback when foreground has moved to us.
    const HWND foreground = ::GetForegroundWindow();
    if (foreground != nullptr && !IsOurWindow(foreground)) {
        m_pasteController.CaptureTargetWindow(foreground);
    }
    if (!EnsureDialog()) {
        return;
    }
    m_outsideDismissTick = 0;
    m_activePopupPosition = popup_position;
    m_resetHistoryListOnOpen = true;
    m_keyboardHandler.ClearHistoryHover();
    m_previewSuppressed = false;
    m_search.SetWindowText(L"");
    HidePreview();
    m_pendingUpdates |= AppConstants::UiUpdate::kHistory | AppConstants::UiUpdate::kLayout;
    PositionPopup(popup_position);

    m_popupVisible = true;
    ShowWindow(SW_SHOW);
    ApplyPendingState();
    m_historyListControls.ResetScrollPositions();
    ScheduleThumbnailViewport();
    ForceForeground(m_hWnd);
    FocusPopupForTyping();
    // The opening click's button-down already passed the hook chain (tray
    // notify runs after that down). Listen immediately so a desktop click
    // does not have to wait out the button release.
    InstallPopupDismissHooks();

    UpdateWindow();
    m_keyboardHandler.UpdateHistoryHoverFromCursor(
        m_items,
        m_historyListControls.HistoryListWindow(),
        m_historyListControls.PinsListWindow(),
        m_popupVisible
    );
}
