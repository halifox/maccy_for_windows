#include "HistoryListControls.h"

#include "Constants.h"
#include "SearchHeaderLayout.h"
#include "UiFont.h"

#include <windowsx.h>

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

bool IsImageRow(const ClipboardItem &item) noexcept {
    return item.has_image && !item.has_files;
}

} // namespace

HistoryListControls::HistoryListControls()
    : m_historyList(this, 0),
      m_pinsList(this, 0) {}

void HistoryListControls::Configure(
    KeyboardHandler &keyboard_handler,
    HistoryRenderer &renderer,
    HWND search_window,
    std::vector<ClipboardItem> &items,
    std::wstring &search_query,
    bool &loading_list,
    bool &popup_visible,
    FooterUpdateCallback request_footer_update,
    PasteCallback paste_item,
    SelectionCallback selection_changed,
    int image_max_height
) {
    m_keyboardHandler = &keyboard_handler;
    m_renderer = &renderer;
    m_search.Attach(search_window);
    m_items = &items;
    m_searchQuery = &search_query;
    m_loadingList = &loading_list;
    m_popupVisible = &popup_visible;
    m_requestFooterUpdate = std::move(request_footer_update);
    m_pasteItem = std::move(paste_item);
    m_selectionChanged = std::move(selection_changed);
    m_imageMaxHeight = image_max_height;
    RefreshItemHeights();
}

int HistoryListControls::ItemHeightPixels() const noexcept {
    const HWND list = m_historyList.m_hWnd != nullptr ? m_historyList.m_hWnd : m_pinsList.m_hWnd;
    const UINT dpi = UiFont::DpiForWindow(list);
    return SearchHeaderLayout::Scale(AppConstants::UI::kHistoryItemHeight, dpi);
}

int HistoryListControls::RowHeightPixels(const CListBox &list, int row) const noexcept {
    const ClipboardItem *item = nullptr;
    if (row >= 0 && m_items != nullptr) {
        const DWORD_PTR index = list.GetItemData(row);
        if (index < m_items->size()) {
            item = &(*m_items)[index];
        }
    }
    return HeightsForDpi(UiFont::DpiForWindow(list.m_hWnd)).ForItem(item);
}

int HistoryListControls::RowHeights::ForItem(const ClipboardItem *item) const noexcept {
    return item != nullptr && IsImageRow(*item) ? image : text;
}

HistoryListControls::RowHeights HistoryListControls::HeightsForDpi(UINT dpi) const noexcept {
    const int base_height = SearchHeaderLayout::Scale(AppConstants::UI::kHistoryItemHeight, dpi);
    const int max_height = SearchHeaderLayout::Scale(m_imageMaxHeight, dpi);
    const int padding = SearchHeaderLayout::Scale(8, dpi);
    return {base_height, std::max(base_height, max_height + padding)};
}

void HistoryListControls::RefreshItemHeights() noexcept {
    const UINT dpi = UiFont::DpiForWindow(m_historyList.m_hWnd);
    if (m_itemHeightDpi == dpi) {
        return;
    }
    m_itemHeightDpi = dpi;
    UpdateAllItemHeights();
}

int HistoryListControls::TotalHeightPixels(const CListBox &list) const noexcept {
    int height = 0;
    const int count = list.GetCount();
    for (int row = 0; row < count; ++row) {
        height += std::max(0, list.GetItemHeight(row));
    }
    return height;
}

bool HistoryListControls::DeferListRefresh() noexcept {
    if (!m_wheelGesture) {
        return false;
    }
    m_refreshAfterWheel = true;
    return true;
}

void HistoryListControls::InvalidateLists() {
    for (CListBox *list : {&m_historyList, &m_pinsList}) {
        if (list->m_hWnd != nullptr) {
            list->Invalidate(FALSE);
        }
    }
}

void HistoryListControls::FinishWheelGesture() {
    m_wheelGesture = false;
    if (!m_refreshAfterWheel) {
        return;
    }
    m_refreshAfterWheel = false;
    InvalidateLists();
}

int HistoryListControls::WheelPageRows(const CListBox &list) const {
    RECT client{};
    if (list.m_hWnd == nullptr || !list.GetClientRect(&client) || client.bottom <= 0) {
        return 1;
    }
    const int count = list.GetCount();
    int rows = 0;
    int y = 0;
    for (int row = list.GetTopIndex(); row < count && y < client.bottom; ++row) {
        const int height = std::max(1, list.GetItemHeight(row));
        if (y > 0 && y + height > client.bottom) {
            break;
        }
        y += height;
        ++rows;
    }
    return std::max(rows, 1);
}

int ItemSpanPixels(const CListBox &list, int from, int to) {
    int pixels = 0;
    const int start = std::min(from, to);
    const int end = std::max(from, to);
    for (int row = start; row < end; ++row) {
        pixels += std::max(1, list.GetItemHeight(row));
    }
    return pixels;
}

int MaximumTopIndex(const CListBox &list) {
    const int count = list.GetCount();
    RECT client{};
    if (count <= 0 || !list.GetClientRect(&client) || client.bottom <= 0) {
        return 0;
    }
    // Largest top index whose rows through the last item still fit. Stopping on
    // the row that overflows leaves the last item clipped at the bottom.
    int used = 0;
    for (int row = count - 1; row >= 0; --row) {
        const int height = std::max(1, list.GetItemHeight(row));
        if (used + height > client.bottom) {
            return std::min(row + 1, count - 1);
        }
        used += height;
    }
    return 0;
}

void SyncVerticalScroll(const CListBox &list) {
    if (list.m_hWnd == nullptr) {
        return;
    }
    SCROLLINFO info{};
    info.cbSize = sizeof(info);
    info.fMask = SIF_POS;
    info.nPos = list.GetTopIndex();
    ::SetScrollInfo(list.m_hWnd, SB_VERT, &info, TRUE);
}

void HistoryListControls::ScrollWheel(CListBox &list, int delta) {
    if (list.m_hWnd == nullptr || delta == 0) {
        return;
    }
    m_wheelRemainder += delta;
    UINT lines_per_notch = 3;
    ::SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines_per_notch, 0);
    if (lines_per_notch == 0) {
        m_wheelRemainder = 0;
        return;
    }
    const int notches = m_wheelRemainder / WHEEL_DELTA;
    m_wheelRemainder -= notches * WHEEL_DELTA;
    if (notches == 0 || list.GetCount() <= 0) {
        return;
    }

    const int step = lines_per_notch == WHEEL_PAGESCROLL
        ? WheelPageRows(list)
        : static_cast<int>(lines_per_notch);
    const int top = list.GetTopIndex();
    int target = top - notches * std::max(step, 1);
    const int maximum_top = MaximumTopIndex(list);
    if (target < 0) {
        target = 0;
    } else if (target > maximum_top) {
        target = maximum_top;
    }
    if (target == top) {
        return;
    }

    const int pixels = ItemSpanPixels(list, top, target);
    // Wheel up reveals earlier items, so the existing rows move downward.
    const int dy = target > top ? -pixels : pixels;

    // Keep the bits that are still on screen and paint only the new strip.
    // The variable-height listbox otherwise repaints every row on each notch.
    list.SetRedraw(FALSE);
    list.SetTopIndex(target);
    list.SetRedraw(TRUE);
    list.ValidateRect(nullptr);
    SyncVerticalScroll(list);

    RECT client{};
    list.GetClientRect(&client);
    ::ScrollWindowEx(
        list.m_hWnd,
        0,
        dy,
        &client,
        &client,
        nullptr,
        nullptr,
        SW_INVALIDATE | SW_ERASE
    );
    list.UpdateWindow();
}

void HistoryListControls::UpdateAllItemHeights() noexcept {
    for (CListBox *list : {&m_historyList, &m_pinsList}) {
        if (list->m_hWnd == nullptr || m_items == nullptr) {
            continue;
        }
        const RowHeights heights = HeightsForDpi(UiFont::DpiForWindow(list->m_hWnd));
        int row = 0;
        for (const auto &item : *m_items) {
            if (item.pinned == (list == &m_pinsList)) {
                list->SetItemHeight(row++, static_cast<UINT>(heights.ForItem(&item)));
            }
        }
    }
}

void HistoryListControls::ReplaceItems(std::vector<ClipboardItem> items) {
    struct ListUpdate {
        CListBox &list;
        std::vector<size_t> indices;
        std::vector<size_t> old_indices;
        std::vector<std::wstring> inserted_text;
        int old_count = 0;
        int prefix = 0;
        int suffix = 0;
        bool drop_last = false;
    };
    ListUpdate history{m_historyList};
    ListUpdate pins{m_pinsList};
    // The unsorted native lists follow each section's order in the model.
    for (size_t index = 0; index < m_items->size(); ++index) {
        auto &update = (*m_items)[index].pinned ? pins : history;
        update.old_indices.push_back(index);
    }
    for (size_t index = 0; index < items.size(); ++index) {
        auto &update = items[index].pinned ? pins : history;
        update.indices.push_back(index);
    }

    // Prepare both updates before touching the native lists so allocation failure
    // cannot leave their item data pointing into different versions of the history.
    for (ListUpdate *update : {&history, &pins}) {
        auto &[list, indices, old_indices, inserted_text, old_count, prefix, suffix, drop_last] = *update;
        if (list.m_hWnd == nullptr) {
            continue;
        }
        old_count = list.GetCount();
        const int new_count = static_cast<int>(indices.size());
        const auto matches = [&](int old_row, int new_row) {
            if (static_cast<size_t>(old_count) != old_indices.size()) {
                return false;
            }
            const size_t old_index = old_indices[old_row];
            const auto &old_item = (*m_items)[old_index];
            const auto &new_item = items[indices[new_row]];
            return old_item.id == new_item.id &&
                old_item.title == new_item.title && old_item.preview == new_item.preview &&
                old_item.has_image == new_item.has_image && old_item.has_files == new_item.has_files &&
                old_item.file_paths == new_item.file_paths;
        };
        const int shared_count = std::min(old_count, new_count);
        while (prefix < shared_count && matches(prefix, prefix)) {
            ++prefix;
        }
        while (prefix + suffix < shared_count &&
               matches(old_count - suffix - 1, new_count - suffix - 1)) {
            ++suffix;
        }
        if (update == &history && old_count == new_count && old_count > 1 &&
            prefix == 0 && suffix == 0) {
            int shifted = 0;
            while (shifted < old_count - 1 && matches(shifted, shifted + 1)) {
                ++shifted;
            }
            if (shifted == old_count - 1) {
                drop_last = true;
                --old_count;
                suffix = old_count;
            }
        }
        inserted_text.reserve(new_count - prefix - suffix);
        for (int row = prefix; row < new_count - suffix; ++row) {
            inserted_text.push_back(m_renderer->DisplayText(items[indices[row]]));
        }
    }

    const auto fail_update = [&] {
        // A failed native operation can leave either list holding indices for the new model.
        for (CListBox *list : {&m_historyList, &m_pinsList}) {
            if (list->m_hWnd != nullptr) {
                list->ResetContent();
            }
        }
        m_items->clear();
        throw std::runtime_error("Failed to update history list rows");
    };
    for (ListUpdate *update : {&history, &pins}) {
        auto &[list, indices, old_indices, inserted_text, old_count, prefix, suffix, drop_last] = *update;
        if (list.m_hWnd == nullptr) {
            continue;
        }
        if (drop_last && list.DeleteString(old_count) == LB_ERR) {
            fail_update();
        }
        if (prefix == 0 && suffix == 0 && old_count > 0) {
            list.ResetContent();
        } else {
            for (int row = old_count - suffix - 1; row >= prefix; --row) {
                if (list.DeleteString(row) == LB_ERR) {
                    fail_update();
                }
            }
        }

        const auto set_index = [&](int row, size_t old_index, size_t index) {
            if (old_index != index &&
                list.SetItemData(row, static_cast<DWORD_PTR>(index)) == LB_ERR) {
                fail_update();
            }
        };
        for (int row = 0; row < prefix; ++row) {
            set_index(row, old_indices[row], indices[row]);
        }

        if (inserted_text.size() > 1) {
            constexpr size_t max_bytes = (std::numeric_limits<int>::max)();
            size_t bytes = 0;
            for (const auto &text : inserted_text) {
                const size_t chars = std::char_traits<wchar_t>::length(text.c_str());
                if (chars >= (max_bytes - bytes) / sizeof(wchar_t)) {
                    bytes = 0;
                    break;
                }
                bytes += (chars + 1) * sizeof(wchar_t);
            }
            if (bytes != 0) {
                list.InitStorage(static_cast<int>(inserted_text.size()), static_cast<UINT>(bytes));
            }
        }

        const RowHeights heights = HeightsForDpi(UiFont::DpiForWindow(list.m_hWnd));
        int row = prefix;
        for (size_t offset = 0; offset < inserted_text.size(); ++offset) {
            const size_t index = indices[prefix + offset];
            m_measuringList = list.m_hWnd;
            m_measuringHeight = heights.ForItem(&items[index]);
            const wchar_t *text = inserted_text[offset].c_str();
            const int inserted = suffix == 0 ? list.AddString(text) : list.InsertString(row, text);
            m_measuringList = nullptr;
            if (inserted != row || list.SetItemData(row, static_cast<DWORD_PTR>(index)) == LB_ERR) {
                fail_update();
            }
            ++row;
        }
        for (int offset = 0; offset < suffix; ++offset) {
            set_index(row, old_indices[old_count - suffix + offset], indices[row]);
            ++row;
        }
    }
    *m_items = std::move(items);
}

void HistoryListControls::ResetScrollPositions() noexcept {
    for (CListBox *list : {&m_historyList, &m_pinsList}) {
        if (list->m_hWnd != nullptr) {
            list->SetTopIndex(0);
        }
    }
}

void HistoryListControls::SetImageMaxHeight(int image_max_height) noexcept {
    m_imageMaxHeight = std::clamp(image_max_height, 1, 200);
    UpdateAllItemHeights();
}

void HistoryListControls::Shutdown() noexcept {
    for (CListBox *list : {&m_historyList, &m_pinsList}) {
        if (list->m_hWnd != nullptr) {
            list->KillTimer(AppConstants::Timer::kHistoryHover);
        }
    }
    m_itemHeightDpi = 0;
    m_keyboardHandler = nullptr;
    m_renderer = nullptr;
    m_search.Detach();
    m_items = nullptr;
    m_searchQuery = nullptr;
    m_loadingList = nullptr;
    m_popupVisible = nullptr;
    m_requestFooterUpdate = {};
    m_pasteItem = {};
    m_selectionChanged = {};
}

CListBox &HistoryListControls::CurrentHistoryList() noexcept {
    return m_historyList.GetCurrentMessage() != nullptr ? m_historyList : m_pinsList;
}

bool HistoryListControls::IsConfigured() const noexcept {
    return m_keyboardHandler != nullptr && m_renderer != nullptr && m_items != nullptr &&
        m_searchQuery != nullptr && m_loadingList != nullptr && m_popupVisible != nullptr;
}

LRESULT HistoryListControls::OnHistoryListMouseMove(
    UINT,
    WPARAM,
    LPARAM lParam,
    BOOL &handled
) {
    if (IsConfigured()) {
        CListBox &list = CurrentHistoryList();
        m_keyboardHandler->OnHistoryMouseMove(
            list.m_hWnd,
            POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)},
            *m_items,
            m_historyList,
            m_pinsList,
            *m_popupVisible
        );
    }
    handled = FALSE;
    return 0;
}

LRESULT HistoryListControls::OnHistoryListMouseLeave(UINT, WPARAM, LPARAM, BOOL &handled) {
    if (m_keyboardHandler != nullptr) {
        m_keyboardHandler->OnHistoryMouseLeave();
    }
    handled = FALSE;
    return 0;
}

LRESULT HistoryListControls::OnHistoryListKeyDown(
    UINT message,
    WPARAM key,
    LPARAM,
    BOOL &handled
) {
    if (!IsConfigured()) {
        handled = FALSE;
        return 0;
    }

    if (m_requestFooterUpdate) {
        m_requestFooterUpdate(message, key);
    }
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) &&
        m_keyboardHandler->HandlePopupKey(key, m_search, *m_items)) {
        handled = TRUE;
        return 0;
    }
    handled = FALSE;
    return 0;
}

LRESULT HistoryListControls::OnHistoryListChar(
    UINT,
    WPARAM character,
    LPARAM,
    BOOL &handled
) {
    if (IsConfigured() && m_keyboardHandler->ShouldIgnoreShortcutChar(character)) {
        handled = TRUE;
        return 0;
    }
    if (IsConfigured() && character >= 0x20 && character != 0x7f) {
        m_keyboardHandler->TypeToSearch(character, m_search);
        handled = TRUE;
    } else {
        handled = FALSE;
    }
    return 0;
}

LRESULT HistoryListControls::OnHistoryListButtonUp(
    UINT,
    WPARAM,
    LPARAM lParam,
    BOOL &handled
) {
    if (IsConfigured()) {
        CListBox &list = CurrentHistoryList();
        const int index = m_keyboardHandler->HistoryItemAtPoint(
            list.m_hWnd,
            POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)},
            m_historyList,
            m_pinsList,
            *m_items
        );
        if (index >= 0 && m_pasteItem) {
            m_pasteItem(index);
        }
    }
    handled = TRUE;
    return 0;
}

LRESULT HistoryListControls::OnHistoryListScroll(
    UINT message,
    WPARAM wParam,
    LPARAM lParam,
    BOOL &handled
) {
    CContainedWindowT<CListBox> &listWindow =
        m_historyList.GetCurrentMessage() != nullptr ? m_historyList : m_pinsList;
    if (message == WM_MOUSEWHEEL) {
        m_wheelGesture = true;
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        MSG pending{};
        while (::PeekMessageW(
            &pending,
            listWindow.m_hWnd,
            WM_MOUSEWHEEL,
            WM_MOUSEWHEEL,
            PM_REMOVE
        )) {
            delta += GET_WHEEL_DELTA_WPARAM(pending.wParam);
        }
        ScrollWheel(listWindow, delta);
        if (IsConfigured()) {
            listWindow.SetTimer(AppConstants::Timer::kHistoryHover, 50, nullptr);
        }
        handled = TRUE;
        return 0;
    }
    const LRESULT result = listWindow.DefWindowProc(message, wParam, lParam);
    if (IsConfigured()) {
        // The row under a stationary cursor changes while the list moves.
        // Update it once the wheel settles instead of on every notch.
        listWindow.SetTimer(AppConstants::Timer::kHistoryHover, 50, nullptr);
    }
    handled = TRUE;
    return result;
}

LRESULT HistoryListControls::OnHistoryListTimer(UINT, WPARAM wParam, LPARAM, BOOL &handled) {
    if (wParam != AppConstants::Timer::kHistoryHover) {
        handled = FALSE;
        return 0;
    }
    handled = TRUE;
    CContainedWindowT<CListBox> &listWindow =
        m_historyList.GetCurrentMessage() != nullptr ? m_historyList : m_pinsList;
    listWindow.KillTimer(AppConstants::Timer::kHistoryHover);
    FinishWheelGesture();
    if (IsConfigured()) {
        m_keyboardHandler->UpdateHistoryHoverFromCursor(
            *m_items,
            m_historyList,
            m_pinsList,
            *m_popupVisible
        );
    }
    return 0;
}

LRESULT HistoryListControls::OnHistoryListSelectionChanged(
    WORD,
    WORD id,
    HWND,
    BOOL &handled
) {
    handled = TRUE;
    if (!IsConfigured() || *m_loadingList) {
        return 0;
    }

    CListBox &list = id == IDC_HISTORY_PINS ? m_pinsList : m_historyList;
    const int selected = list.GetCurSel();
    if (selected == LB_ERR) {
        return 0;
    }

    const int selected_index = m_keyboardHandler->ItemIndexAtRow(list, selected, *m_items);
    if (selected_index < 0) {
        return 0;
    }

    const bool selected_by_mouse =
        m_keyboardHandler->GetHoveredItemIndex() == selected_index;
    m_keyboardHandler->SetActiveHistoryItem(
        selected_index,
        *m_items,
        m_historyList,
        m_pinsList,
        !selected_by_mouse
    );
    if (!selected_by_mouse) {
        m_keyboardHandler->ClearHistoryHover();
        if (m_selectionChanged) {
            m_selectionChanged(m_keyboardHandler->GetActiveItemId());
        }
    }
    return 0;
}

LRESULT HistoryListControls::OnMeasureItem(UINT, WPARAM, LPARAM lParam, BOOL &handled) {
    auto *measure = reinterpret_cast<MEASUREITEMSTRUCT *>(lParam);
    if (measure == nullptr ||
        (measure->CtlID != IDC_HISTORY_LIST && measure->CtlID != IDC_HISTORY_PINS)) {
        handled = FALSE;
        return 0;
    }
    handled = TRUE;
    CListBox &list = measure->CtlID == IDC_HISTORY_PINS ? m_pinsList : m_historyList;
    // During insertion the native row may still be missing or carry default item data.
    measure->itemHeight = static_cast<UINT>(list.m_hWnd == m_measuringList
        ? m_measuringHeight
        : RowHeightPixels(list, static_cast<int>(measure->itemID)));
    return 0;
}

LRESULT HistoryListControls::OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL &handled) {
    auto *draw = reinterpret_cast<DRAWITEMSTRUCT *>(lParam);
    if (!IsConfigured() || draw == nullptr || draw->CtlType != ODT_LISTBOX ||
        (draw->CtlID != IDC_HISTORY_LIST && draw->CtlID != IDC_HISTORY_PINS)) {
        handled = FALSE;
        return 0;
    }

    handled = TRUE;
    m_renderer->DrawHistoryItem(
        draw,
        *m_items,
        m_keyboardHandler->GetActiveItemIndex(),
        m_keyboardHandler->GetActiveFooter(),
        *m_searchQuery
    );
    return 0;
}
