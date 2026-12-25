#pragma once

#include "PlatformConfig.h"
#include "Constants.h"

#include <atlbase.h>
#include <atlapp.h>
#include <atlctrls.h>
#include <atlwin.h>

#include "ApplicationController.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <unordered_set>

#include "HistoryRenderer.h"
#include "HistoryListControls.h"
#include "KeyboardHandler.h"
#include "PasteController.h"
#include "PreviewWorker.h"
#include "PreviewWindow.h"
#include "ThumbnailWorker.h"
#include "PreviewDecoder.h"
#include "SearchHeaderLayout.h"
#include "Settings.h"
#include "ClipboardData.h"
#include "StorageWorker.h"
#include "TrayIcon.h"
#include "resource.h"

class SettingsWindow;

// Main application window - coordinates all components
class MainWindow : public CDialogImpl<MainWindow> {
public:
    enum { IDD = IDD_HISTORY };

    MainWindow(StorageWorker &storage, PreviewWorker &preview, ThumbnailWorker &thumbnails,
               AppSettings settings,
               StorageWorker::IgnoreLists ignored_lists, bool isolated = false);
    ~MainWindow();

    BEGIN_MSG_MAP(MainWindow)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_SIZE, OnSize)
        MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
        MESSAGE_HANDLER(WM_MOVE, OnMove)
        MESSAGE_HANDLER(WM_EXITSIZEMOVE, OnExitSizeMove)
        MESSAGE_HANDLER(WM_ENTERSIZEMOVE, OnEnterSizeMove)
        MESSAGE_HANDLER(WM_GETMINMAXINFO, OnGetMinMaxInfo)
        MESSAGE_HANDLER(WM_NCHITTEST, OnNcHitTest)
        MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
        MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCaptureChanged)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnSearchEditColor)
        MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
        MESSAGE_HANDLER(AppConstants::kPopupDismissMessage, OnPopupDismiss)
        MESSAGE_HANDLER(AppConstants::kHistoryIconMessage, OnHistoryIcons)
        MESSAGE_HANDLER(WM_CLOSE, OnClose)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_CHAR, OnChar)
        MESSAGE_HANDLER(WM_SYSKEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_KEYUP, OnKeyUp)
        MESSAGE_HANDLER(WM_SYSKEYUP, OnKeyUp)
        MESSAGE_HANDLER(WM_IME_STARTCOMPOSITION, OnImeStart)
        MESSAGE_HANDLER(WM_IME_ENDCOMPOSITION, OnImeEnd)
        MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
        MESSAGE_HANDLER(AppConstants::kPreviewWorkerResultMessage, OnPreviewWorkerResult)
        MESSAGE_HANDLER(AppConstants::kThumbnailWorkerResultMessage, OnThumbnailWorkerResult)
        MESSAGE_HANDLER(AppConstants::kThumbnailViewportMessage, OnThumbnailViewport)
        COMMAND_HANDLER(IDC_HISTORY_SEARCH, EN_CHANGE, OnSearchChanged)
        COMMAND_HANDLER(IDC_HISTORY_CLEAR, BN_CLICKED, OnClearHistoryButton)
        COMMAND_HANDLER(IDC_HISTORY_SETTINGS, BN_CLICKED, OnSettingsButton)
        COMMAND_HANDLER(IDC_HISTORY_ABOUT, BN_CLICKED, OnAboutButton)
        COMMAND_HANDLER(IDC_HISTORY_PREVIEW, BN_CLICKED, OnPreviewToggleButton)
        COMMAND_HANDLER(IDC_HISTORY_EXIT, BN_CLICKED, OnExitButton)
        // Preview actions carry an item ID in lParam, so this final WM_COMMAND
        // handler is retained for that nonstandard notification payload.
        MESSAGE_HANDLER(WM_COMMAND, OnCommand)
        REFLECT_NOTIFICATIONS()
    ALT_MSG_MAP(kSearchControlMessageMap)
        MESSAGE_HANDLER(WM_KEYDOWN, OnSearchControlKeyDown)
        MESSAGE_HANDLER(WM_SYSKEYDOWN, OnSearchControlKeyDown)
        MESSAGE_HANDLER(WM_CHAR, OnSearchControlChar)
        MESSAGE_HANDLER(WM_KEYUP, OnSearchControlKeyDown)
        MESSAGE_HANDLER(WM_SYSKEYUP, OnSearchControlKeyDown)
        MESSAGE_HANDLER(WM_IME_STARTCOMPOSITION, OnSearchControlImeStart)
        MESSAGE_HANDLER(WM_IME_ENDCOMPOSITION, OnSearchControlImeEnd)
        MESSAGE_HANDLER(WM_SETFOCUS, OnSearchControlFocusChanged)
        MESSAGE_HANDLER(WM_KILLFOCUS, OnSearchControlFocusChanged)
        MESSAGE_HANDLER(WM_PAINT, OnSearchControlPaint)

    ALT_MSG_MAP(kMenuButtonMessageMap)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMenuButtonMouseMove)
        MESSAGE_HANDLER(WM_KEYDOWN, OnMenuButtonKeyDown)
        MESSAGE_HANDLER(WM_SYSKEYDOWN, OnMenuButtonKeyDown)
        MESSAGE_HANDLER(WM_KEYUP, OnMenuButtonKeyDown)
        MESSAGE_HANDLER(WM_SYSKEYUP, OnMenuButtonKeyDown)
        MESSAGE_HANDLER(WM_CHAR, OnMenuButtonChar)
    ALT_MSG_MAP(kBackgroundMessageMap)
        MESSAGE_HANDLER(WM_CLOSE, OnClose)
        MESSAGE_HANDLER(WM_HOTKEY, OnHotKey)
        MESSAGE_HANDLER(AppConstants::kOpenHotkeyMessage, OnOpenHotkeyMessage)
        MESSAGE_HANDLER(AppConstants::kTrayIconMessage, OnTrayIcon)
        MESSAGE_HANDLER(AppConstants::kUiUpdateMessage, OnUiUpdate)
        MESSAGE_HANDLER(WM_CLIPBOARDUPDATE, OnClipboardUpdate)
        MESSAGE_HANDLER(AppConstants::kStorageWorkerResultMessage, OnStorageWorkerResult)
        MESSAGE_HANDLER(AppConstants::kUpdateCheckerResultMessage, OnUpdateCheckerResult)
        COMMAND_ID_HANDLER(kTrayCommandShow, OnTrayShowCommand)
        COMMAND_ID_HANDLER(kTrayCommandSettings, OnTraySettingsCommand)
        COMMAND_ID_HANDLER(kTrayCommandClear, OnTrayClearCommand)
        COMMAND_ID_HANDLER(kTrayCommandIgnore, OnTrayIgnoreCommand)
        COMMAND_ID_HANDLER(kTrayCommandExit, OnTrayExitCommand)
    END_MSG_MAP()

    bool Initialize();
    void Shutdown();
    bool AddTrayIcon();
    void ShowMainWindow();
    void ExitForInstaller();
    HWND Window() const noexcept { return m_hWnd; }
    bool IsInitialized() const noexcept { return m_initialized; }
    const std::wstring& InitializationError() const noexcept { return m_initializationError; }

private:
    enum : UINT {
        kTrayCommandShow = 1001,
        kTrayCommandSettings = 1002,
        kTrayCommandClear = 1003,
        kTrayCommandIgnore = 1004,
        kTrayCommandExit = 1005
    };

    enum : DWORD {
        kSearchControlMessageMap = 1,
        kMenuButtonMessageMap = 2,
        kBackgroundMessageMap = 3
    };

    class BackgroundWindow : public CWindowImpl<BackgroundWindow> {
    public:
        explicit BackgroundWindow(MainWindow &owner) : m_owner(owner) {}
        DECLARE_WND_CLASS_EX(_T("Maccy.BackgroundWindow"), 0, -1)

        BEGIN_MSG_MAP(BackgroundWindow)
            CHAIN_MSG_MAP_ALT_MEMBER(m_owner, kBackgroundMessageMap)
        END_MSG_MAP()

    private:
        MainWindow &m_owner;
    };

    enum class ExitReason {
        User,
        Installer
    };

    // Search edit rendering
    void DrawSearchCue(CDC dc) const;
    bool IsSearchClearHit(POINT point) const;
    void ClearSearch();
    CButton* CurrentMenuButton() noexcept;
    LRESULT HandleMenuButtonKey(UINT message, WPARAM key, BOOL& handled);

    // Control management
    bool BindControls();
    bool EnsureDialog();
    bool InitializeHistoryControls();
    HWND DialogOwner() const noexcept { return m_hWnd != nullptr ? m_hWnd : m_backgroundWindow.m_hWnd; }
    void ApplyHistoryFonts();
    void LayoutHistoryControls();
    void RedrawHistoryLists();
    void RedrawFooterButtons();
    std::array<CButton, AppConstants::UI::kFooterButtonCount> FooterButtons() const;

    // Window positioning
    void PositionPopup(PopupPosition popup_position);
    HMONITOR SelectedMonitor() const;
    int PopupWidth(UINT dpi) const;
    int PopupHeight(UINT dpi) const;

    // History management
    void RefreshHistory(std::wstring_view query);
    void ApplyHistoryItems(std::wstring query, std::vector<ClipboardItem> items);
    void LoadImageThumbnails();
    void ScheduleThumbnailViewport();
    void ResetImageThumbnails();
    void ApplyDeferredHistoryResult();
    void ApplyHistoryVisibility();
    void SetHistorySearchVisible(bool visible);

    // Preview window (HWND owned by UI thread; payload loaded by PreviewWorker)
    bool EnsurePreviewWindow();
    void RepositionPreviewWindow();
    void SchedulePreviewForItem(sqlite3_int64 item_id);
    void ShowPreviewForItem(sqlite3_int64 item_id);
    void ShowPreviewForCandidate();
    void ShowPreviewForSelection();
    void HidePreview();
    void TogglePreview();
    bool IsPreviewVisible() const noexcept;

    // Actions
    void ShowMainWindow(PopupPosition popup_position);
    void PasteItem(int index);
    void PasteSelectedItem();
    void ToggleSelectedPin();
    void DeleteSelectedItem();
    void ClearHistory(bool all = false);
    void OpenAbout();
    void OpenSettings();
    void ExitApplication(ExitReason reason = ExitReason::User);

    // Utilities
    void UpdateFooterControls();
    void RequestFooterUpdateForKeyMessage(UINT message, WPARAM key);
    void ScheduleSearchFromCurrentEdit();
    void SaveWindowGeometry(bool resized = false);
    void HideMainWindow();
    void DismissPopup();
    int SelectedHistoryIndex() const;
    bool IsOurWindow(HWND window) const;
    bool GetTrayIconRect(RECT &rect) const;
    bool IsTrayPoint(POINT screen_point, int dip_pad) const;
    bool IsPointInPopupUi(POINT screen_point) const;
    bool ConsumeDuplicateTrayOpen(WPARAM click_anchor);
    void TogglePopup(PopupPosition popup_position);
    void FocusPopupForTyping();
    void InstallPopupDismissHooks();
    void UninstallPopupDismissHooks();
    static LRESULT CALLBACK PopupMouseHookProc(int code, WPARAM wParam, LPARAM lParam);
    static DWORD WINAPI PopupMouseHookThread(LPVOID parameter);

    // Tray icon
    void UpdateTrayIcon();
    void ShowTrayMenu();
    void RemoveTrayIcon();

    // Settings
    std::uint32_t ApplySettings(const AppSettings &settings, std::uint32_t requestedUpdates);
    void PersistSettings();
    void SetIgnorePolicy(bool ignore_events, bool ignore_only_next);
    void ToggleIgnoreEvents();
    void SyncOpenSettingsWindow();
    void RequestUiUpdate(std::uint32_t updateMask);
    void ApplyPendingState();
    void OnSettingsChanged(const AppSettings &settings, std::uint32_t requestedUpdates);
    bool StartUpdateCheck(UpdateCheckMode mode);
    void HandleUpdateCheckResult(const UpdateCheckResult &result);

    // Message handlers
    LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSize(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnMove(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnExitSizeMove(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnEnterSizeMove(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnGetMinMaxInfo(UINT, WPARAM, LPARAM lParam, BOOL& handled);
    LRESULT OnNcHitTest(UINT, WPARAM, LPARAM lParam, BOOL& handled);
    LRESULT OnLButtonDown(UINT, WPARAM, LPARAM lParam, BOOL& handled);
    LRESULT OnLButtonUp(UINT, WPARAM, LPARAM lParam, BOOL& handled);
    LRESULT OnCaptureChanged(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSetCursor(UINT, WPARAM, LPARAM lParam, BOOL& handled);
    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnEraseBackground(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnSearchEditColor(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL& handled);
    LRESULT OnPopupDismiss(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnHistoryIcons(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnCommand(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSearchChanged(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnClearHistoryButton(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnSettingsButton(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnAboutButton(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnPreviewToggleButton(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnExitButton(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnTrayShowCommand(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnTraySettingsCommand(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnTrayClearCommand(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnTrayIgnoreCommand(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnTrayExitCommand(WORD, WORD, HWND, BOOL& handled);
    LRESULT OnTimer(UINT, WPARAM wParam, LPARAM, BOOL& handled);
    LRESULT OnHotKey(UINT, WPARAM wParam, LPARAM, BOOL& handled);
    LRESULT OnOpenHotkeyMessage(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL& handled);
    LRESULT OnKeyUp(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnChar(UINT, WPARAM wParam, LPARAM, BOOL& handled);
    LRESULT OnImeStart(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnImeEnd(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnTrayIcon(UINT, WPARAM wParam, LPARAM lParam, BOOL&);
    LRESULT OnUiUpdate(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnClipboardUpdate(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnPreviewWorkerResult(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnThumbnailWorkerResult(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnThumbnailViewport(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnStorageWorkerResult(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnUpdateCheckerResult(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&);

    // Search and menu controls route input through WTL alternate message maps;
    // history lists use the dedicated HistoryListControls message map.
    LRESULT OnSearchControlKeyDown(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSearchControlChar(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSearchControlImeStart(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSearchControlImeEnd(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSearchControlFocusChanged(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSearchControlPaint(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnMenuButtonMouseMove(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnMenuButtonKeyDown(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnMenuButtonChar(UINT, WPARAM, LPARAM, BOOL& handled);

    StorageWorker &m_storage;
    ThumbnailWorker &m_thumbnailWorker;
    AppSettings m_settings;
    bool m_suppressClearAlert = false;
    StorageWorker::IgnoreLists m_ignoredLists;
    PreviewWorker &m_previewWorker;
    ApplicationController m_applicationController;

    // Components
    BackgroundWindow m_backgroundWindow{*this};
    PasteController m_pasteController;
    HistoryRenderer m_historyRenderer;
    KeyboardHandler m_keyboardHandler;
    std::unique_ptr<SettingsWindow> m_settingsWindow;

    // UI controls
    CContainedWindowT<CEdit> m_search;
    HistoryListControls m_historyListControls;
    CContainedWindowT<CButton> m_previewToggle;
    CToolTipCtrl m_tooltips;
    CContainedWindowT<CButton> m_footerClear;
    CContainedWindowT<CButton> m_footerSettings;
    CContainedWindowT<CButton> m_footerAbout;
    CContainedWindowT<CButton> m_footerExit;

    // History data
    std::vector<ClipboardItem> m_items;
    std::wstring m_searchQuery;
    sqlite3_int64 m_previewCandidateId = 0;
    sqlite3_int64 m_previewItemId = 0;
    bool m_previewSuppressed = false;
    bool m_popupVisible = false;
    // Outside click on the tray icon's padding. NIN_SELECT for that same
    // gesture must not reopen the popup the hook just closed.
    DWORD m_outsideDismissTick = 0;
    POINT m_outsideDismissPoint{};
    mutable RECT m_cachedTrayRect{};
    mutable bool m_hasCachedTrayRect = false;
    // Click-outside hook runs on its own thread so a slow paint cannot stall the cursor.
    HANDLE m_dismissHookThread = nullptr;
    DWORD m_dismissHookThreadId = 0;
    HANDLE m_dismissHookReady = nullptr;
    static HHOOK s_popupMouseHook;
    static MainWindow* s_dismissHookOwner;
    bool m_searchClearPressed = false;
    PopupPosition m_activePopupPosition = PopupPosition::Cursor;
    bool m_loadingList = false;
    bool m_resetHistoryListOnOpen = false;
    std::uint32_t m_pendingUpdates = 0;
    bool m_updateMessagePosted = false;
    std::uint64_t m_historyGeneration = 0;
    struct DeferredHistoryResult {
        std::uint64_t generation = 0;
        std::wstring query;
        std::vector<ClipboardItem> items;
    };
    std::optional<DeferredHistoryResult> m_deferredHistoryResult;
    struct ThumbnailVersion {
        sqlite3_int64 copied_at;
        int copy_count;
        bool operator==(const ThumbnailVersion &) const = default;
    };
    std::unordered_set<sqlite3_int64> m_thumbnailFailures;
    struct ThumbnailRow {
        CListBox *list;
        int row;
        size_t item_index;
    };
    std::unordered_map<sqlite3_int64, ThumbnailRow> m_thumbnailRows;
    std::unordered_map<sqlite3_int64, std::uint64_t> m_thumbnailRequests;
    std::uint64_t m_nextThumbnailRequest = 0;
    std::uint64_t m_thumbnailGeneration = 0;
    UINT m_thumbnailDpi = 0;
    UINT m_thumbnailHeight = 0;
    bool m_thumbnailViewportPosted = false;
    int m_thumbnailPinsTop = LB_ERR;
    int m_thumbnailHistoryTop = LB_ERR;

    // Layout
    SearchHeaderLayout::Geometry m_searchHeader{};
    int m_pinSeparatorY = -1;
    int m_footerSeparatorY = -1;

    // Preview state
    PreviewWindow m_previewWindow;
    std::wstring m_previewTip;
    std::uint64_t m_previewGeneration = 0;
    bool m_pasteInProgress = false;

    // Tray icon
    TrayIcon m_trayIcon;

    // State flags
    bool m_modalShowing = false;
    bool m_exiting = false;
    bool m_trayMenuShowing = false;
    bool m_isolated = false;
    bool m_initialized = false;
    bool m_dialogInitialized = false;
    bool m_creatingDialog = false;
    std::wstring m_initializationError;
};
