#include "shell.h"
#include "paper.h"
#include <imm.h>
#include <lvgl/drivers/windows/lv_windows_input.h>
#include <lvgl/indev/lv_indev.h>
#include <wchar.h>

/* Match echoed IME results on the display's Windows message thread. */
static __declspec(thread) struct {
    bool active, cancelled;
    wchar_t result[AETHER_MARKDOWN_BYTES];
    int next, count;
} ime;

static bool input_caret(VerseApp *app, lv_area_t *caret)
{
    if (app->transition || app->menu) {
        return false;
    }
    lv_obj_t *editor = app->dialog_overlay ? toolbar_dialog_input(app) : app->editor;
    if (!editor) {
        return !app->dialog_overlay && paper_caret(app, caret);
    }
    if ((!app->dialog_overlay && lv_group_get_focused(lv_group_get_default()) != editor) ||
        lv_obj_is_disabled(editor) || !lv_obj_is_visible(editor)) {
        return false;
    }
    lv_obj_t *label = lv_textarea_get_label(editor);
    const lv_font_t *font = label ? lv_obj_get_style_text_font(label, LV_PART_MAIN) : NULL;
    if (!font) {
        return false;
    }
    lv_area_t text, bounds;
    lv_point_t pos = {0};
    lv_obj_get_coords(editor, &bounds);
    /* Absolute label coordinates already include padding and scrolling. */
    lv_obj_get_content_coords(label, &text);
    uint32_t cursor = lv_textarea_get_cursor_pos(editor);
    lv_label_get_letter_pos(label, cursor, &pos);
    int32_t height = lv_font_get_line_height(font);
    if (height <= 0 || bounds.y2 - bounds.y1 + 1 < height) {
        return false;
    }
    /* At a full line's end LVGL wraps the insertion space to the next row. */
    if (text.x1 + pos.x + lv_font_get_glyph_width(font, ' ', 0) > text.x2 &&
        !lv_textarea_get_one_line(editor)) {
        const char *value = lv_label_get_text(label);
        char ch = value[aether_markdown_document_offset(value, (int32_t)cursor)];
        if (!ch || ch == '\n' || ch == '\r') {
            pos.x = 0;
            pos.y += height + lv_obj_get_style_text_line_space(label, LV_PART_MAIN);
        }
    }
    int32_t x = LV_CLAMP(bounds.x1, text.x1 + pos.x, bounds.x2);
    int32_t y = LV_CLAMP(bounds.y1, text.y1 + pos.y, bounds.y2 - height + 1);
    lv_area_set(caret, x, y, x, y + height - 1);
    return true;
}

static bool ime_rect(HWND window, const lv_area_t *area, RECT *client)
{
    /* LVGL already uses per-monitor client pixels at this DPI. */
    POINT origin = {0};
    RECT bounds;
    if (!GetClientRect(window, &bounds) || !ClientToScreen(window, &origin) ||
        !OffsetRect(&bounds, origin.x, origin.y)) {
        return false;
    }
    RECT screen = {origin.x + area->x1, origin.y + area->y1,
                   origin.x + area->x2 + 1, origin.y + area->y2 + 1};
    return IntersectRect(client, &screen, &bounds) &&
           OffsetRect(client, -origin.x, -origin.y);
}

static void position_ime(VerseApp *app)
{
    HWND window = app->window;
    if (!IsWindow(window) || GetFocus() != window || ime.cancelled) {
        return;
    }
    lv_area_t area;
    lv_lock();
    bool ready = input_caret(app, &area);
    lv_unlock();
    RECT caret;
    if (!ready || !ime_rect(window, &area, &caret)) {
        return;
    }
    HIMC context = ImmGetContext(window);
    if (context) {
        COMPOSITIONFORM composition = {0};
        composition.dwStyle = CFS_POINT;
        composition.ptCurrentPos = (POINT){caret.left, caret.top};
        CANDIDATEFORM candidate = {0};
        candidate.dwStyle = CFS_EXCLUDE;
        candidate.ptCurrentPos = (POINT){caret.left, caret.bottom};
        candidate.rcArea = caret;
        /* Independent hints: unsupported styles leave placement to the IME. */
        ImmSetCompositionWindow(context, &composition);
        if (!ImmSetCandidateWindow(context, &candidate)) {
            candidate.dwStyle = CFS_CANDIDATEPOS;
            ImmSetCandidateWindow(context, &candidate);
        }
        ImmReleaseContext(window, context);
    }
}

static void cancel_ime(HWND window)
{
    ime.count = 0;
    if (ime.active) {
        ime.active = false;
        ime.cancelled = true;
        HIMC context = IsWindow(window) ? ImmGetContext(window) : NULL;
        if (context) {
            ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
            ImmReleaseContext(window, context);
        }
    }
}

static bool commit_ime(VerseApp *app)
{
    HWND window = app->window;
    if (!IsWindow(window) || GetFocus() != window) {
        return true;
    }
    HIMC context = ImmGetContext(window);
    if (!context) {
        return false;
    }
    ime.count = 0;
    LONG bytes = ImmGetCompositionStringW(context, GCS_RESULTSTR, NULL, 0);
    bool fits = bytes > 0 && bytes < (LONG)sizeof(ime.result) && bytes % 2 == 0;
    bool read = fits && ImmGetCompositionStringW(context, GCS_RESULTSTR, ime.result,
                                                  (DWORD)bytes) == bytes;
    ImmReleaseContext(window, context);
    if (!read) {
        return bytes >= 0 && !fits;
    }
    char utf8[AETHER_MARKDOWN_BYTES];
    int units = bytes / (int)sizeof(wchar_t);
    int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, ime.result,
                                     units, utf8, AETHER_MARKDOWN_BYTES - 1, NULL, NULL);
    ime.next = 0;
    ime.count = units;
    if (length && !wmemchr(ime.result, 0, (size_t)units)) {
        utf8[length] = 0;
        lv_area_t caret;
        lv_lock();
        if (input_caret(app, &caret)) {
            lv_obj_t *field = toolbar_dialog_input(app);
            if (field) {
                lv_textarea_add_text(field, utf8);
            } else if (!app->dialog_overlay) {
                commit_input(app, utf8);
            }
        }
        lv_unlock();
    }
    return true;
}

static LRESULT composition(VerseApp *app, UINT msg, WPARAM key, LPARAM data)
{
    HWND window = app->window;
    if (msg == WM_IME_SETCONTEXT) {
        /* The driver passes wParam twice here, losing the system UI flags. */
        if (key) {
            data |= (LPARAM)(ISC_SHOWUICOMPOSITIONWINDOW | ISC_SHOWUICANDIDATEWINDOW);
        }
        return DefWindowProcW(window, msg, key, data);
    }
    if (msg == WM_IME_STARTCOMPOSITION) {
        ime.count = 0;
        ime.cancelled = false;
        ime.active = true;
        LRESULT result = CallWindowProcW(app->driver, window, msg, key, data);
        position_ime(app);
        return result;
    }
    if (ime.cancelled) {
        return 0;
    }
    if ((data & GCS_RESULTSTR) && commit_ime(app)) {
        data &= ~(LPARAM)(GCS_RESULTSTR | GCS_RESULTCLAUSE |
                          GCS_RESULTREADSTR | GCS_RESULTREADCLAUSE);
        if (!(data & GCS_COMPSTR)) {
            return 0;
        }
    }
    if (data & GCS_COMPSTR) {
        ime.active = true;
    }
    position_ime(app);
    return CallWindowProcW(app->driver, window, msg, key, data);
}

static LRESULT CALLBACK window_proc(HWND window, UINT msg, WPARAM key, LPARAM data)
{
    VerseApp *app = GetPropW(window, L"Verse.Owner");
    if (!app) {
        return DefWindowProcW(window, msg, key, data);
    }
    if (!app->driver && msg != WM_NCCALCSIZE && msg != WM_GETMINMAXINFO) {
        return DefWindowProcW(window, msg, key, data);
    }
    if (msg == WM_NCCALCSIZE && key) {
        return 0;
    }
    if (msg == WM_SIZE) {
        LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
        LONG_PTR updated = IsZoomed(window)
            ? style & ~(LONG_PTR)WS_THICKFRAME
            : style | WS_THICKFRAME;
        if (updated != style) {
            SetLastError(ERROR_SUCCESS);
            LONG_PTR previous = SetWindowLongPtrW(window, GWL_STYLE, updated);
            if (previous == 0 && GetLastError() != ERROR_SUCCESS) {
                return 0;
            }
            SetWindowPos(window, NULL, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
    }
    if (msg == WM_NCHITTEST) {
        bool maximized = IsZoomed(window) != FALSE;
        POINT point = {(short)LOWORD(data), (short)HIWORD(data)};
        ScreenToClient(window, &point);
        RECT client;
        GetClientRect(window, &client);
        int edge = GetSystemMetrics(SM_CXSIZEFRAME) +
                   GetSystemMetrics(SM_CXPADDEDBORDER);
        if (!maximized) {
            if (point.y < edge && point.x < edge) return HTTOPLEFT;
            if (point.y < edge && point.x >= client.right - edge) return HTTOPRIGHT;
            if (point.y >= client.bottom - edge && point.x < edge) {
                return HTBOTTOMLEFT;
            }
            if (point.y >= client.bottom - edge &&
                point.x >= client.right - edge) {
                return HTBOTTOMRIGHT;
            }
            if (point.y < edge) return HTTOP;
            if (point.y >= client.bottom - edge) return HTBOTTOM;
            if (point.x < edge) return HTLEFT;
            if (point.x >= client.right - edge) return HTRIGHT;
        }

        if (point.y >= 46) {
            return HTCLIENT;
        }
        lv_lock();
        lv_point_t local = {point.x, point.y};
        lv_obj_t *target = lv_indev_search_obj(app->screen, &local);
        bool clickable = target && target != app->screen &&
                         lv_obj_is_clickable(target);
        lv_unlock();
        return clickable ? HTCLIENT : HTCAPTION;
    }
    if (msg == WM_IME_SETCONTEXT || msg == WM_IME_STARTCOMPOSITION ||
        msg == WM_IME_COMPOSITION) {
        return composition(app, msg, key, data);
    }
    if (msg == WM_IME_ENDCOMPOSITION) {
        ime.active = false;
    }
    if (msg == WM_IME_CHAR && ime.cancelled) {
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) {
        POINT point = {(short)LOWORD(data), (short)HIWORD(data)};
        lv_lock();
        lv_point_t local = {point.x, point.y};
        lv_obj_t *target = lv_indev_search_obj(app->screen, &local);
        bool clickable = target && target != app->screen &&
                         lv_obj_is_clickable(target);
        lv_unlock();
        if (point.y < 46 && !clickable && !IsZoomed(window)) {
            cancel_ime(window);
            RECT bounds;
            if (GetCursorPos(&app->window_drag_origin) &&
                GetWindowRect(window, &bounds)) {
                app->window_drag_position.x = bounds.left;
                app->window_drag_position.y = bounds.top;
                app->window_moving = SetCapture(window) == window;
            }
            return 0;
        }
    }
    if (app->window_moving && msg == WM_MOUSEMOVE) {
        POINT cursor;
        if (GetCursorPos(&cursor)) {
            int x = app->window_drag_position.x + cursor.x -
                    app->window_drag_origin.x;
            int y = app->window_drag_position.y + cursor.y -
                    app->window_drag_origin.y;
            SetWindowPos(window, NULL, x, y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    if (app->window_moving && msg == WM_LBUTTONUP) {
        app->window_moving = false;
        ReleaseCapture();
        return 0;
    }
    if (app->window_moving && msg == WM_CAPTURECHANGED) {
        app->window_moving = false;
        return 0;
    }
    if (msg == WM_KILLFOCUS || msg == WM_CANCELMODE || msg == WM_CLOSE ||
        msg == WM_DESTROY || msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
        msg == WM_NCLBUTTONDOWN || msg == WM_MBUTTONDOWN) {
        cancel_ime(window);
        if (msg == WM_KILLFOCUS || msg == WM_CANCELMODE) {
            lv_lock();
            paper_blink_reset(app);
            lv_unlock();
        }
    }
    if (ime.active && (msg == WM_CHAR ||
        ((msg == WM_KEYDOWN || msg == WM_KEYUP) &&
         (key == VK_RETURN || key == VK_BACK || key == VK_DELETE ||
          (key >= VK_LEFT && key <= VK_DOWN))))) {
        return 0;
    }
    if (msg == WM_KEYDOWN) {
        ime.count = 0;
        ime.cancelled = false;
        if (ime.active && (key == VK_ESCAPE || key == VK_TAB)) {
            cancel_ime(window);
            if (key == VK_ESCAPE) {
                return 0;
            }
        }
    }
    /* Suppress only the UTF-16 sequence echoed by the active IME result. */
    if ((msg == WM_CHAR || msg == WM_IME_CHAR) && ime.next < ime.count) {
        if (key == (WPARAM)ime.result[ime.next]) {
            ++ime.next;
            return 0;
        }
        ime.count = 0;
    }
    if (msg == WM_CLOSE) {
        InterlockedExchange(&app->command, QUIT);
        return 0;
    }
    if (msg == WM_APP + 1 && InterlockedCompareExchange(&app->closing, 0, 0)) {
        if (!DestroyWindow(window)) {
            InterlockedExchange(&app->closing, 0);
        }
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        LRESULT result = CallWindowProcW(app->driver, window, msg, key, data);
        RemovePropW(window, L"Verse.Owner");
        return result;
    }
    if (msg == WM_PRINTCLIENT || (msg == WM_PRINT && (data & PRF_CLIENT))) {
        return window_print_client(app, window, msg, key, data);
    }
    if (msg == WM_GETMINMAXINFO) {
        MINMAXINFO *limits = (MINMAXINFO *)data;
        limits->ptMinTrackSize = (POINT){680, 530};
        MONITORINFO monitor = {.cbSize = sizeof(monitor)};
        if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST),
                             &monitor)) {
            limits->ptMaxPosition.x = monitor.rcWork.left - monitor.rcMonitor.left;
            limits->ptMaxPosition.y = monitor.rcWork.top - monitor.rcMonitor.top;
            limits->ptMaxSize.x = monitor.rcWork.right - monitor.rcWork.left;
            limits->ptMaxSize.y = monitor.rcWork.bottom - monitor.rcWork.top;
        }
        return 0;
    }
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) &&
        GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) < 0) {
        if (key == 'T') {
            queue_command(app, INSERT_TABLE);
            return 0;
        }
        if (key == 'C') {
            queue_command(app, CODE_BLOCK);
            return 0;
        }
        if (key == 'B') {
            queue_command(app, FORMULA_BLOCK);
            return 0;
        }
    }
    if (msg == WM_KEYDOWN && key == VK_RETURN && app->dialog_overlay &&
        GetKeyState(VK_CONTROL) < 0) {
        queue_command(app, COMMIT_TOOLBAR_DIALOG);
        return 0;
    }
    if (msg == WM_KEYDOWN && key == VK_TAB && app->dialog_overlay) {
        lv_lock();
        bool handled = toolbar_dialog_tab(app, GetKeyState(VK_SHIFT) < 0);
        lv_unlock();
        if (handled) {
            return 0;
        }
    }
    if (msg == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0) {
        Command command = menu_shortcut(key, GetKeyState(VK_SHIFT) < 0);
        if (command != NONE) {
            cancel_ime(window);
            queue_command(app, command);
            return 0;
        }
    }
    if (paper_task_pointer(app, msg, data)) {
        return 0;
    }
    if (!app->dialog_overlay && paper_message(app, msg, key, data)) {
        return 0;
    }
    /* The Windows driver samples the last mouse move, not the position in
     * the button message. Keep click coordinates correct even on touch. */
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP) {
        lv_lock();
        CallWindowProcW(app->driver, window, WM_MOUSEMOVE, key, data);
        LRESULT result = CallWindowProcW(app->driver, window, msg, key, data);
        lv_indev_t *pointer = lv_windows_acquire_pointer_indev(lv_display_get_default());
        if (pointer) {
            if (msg == WM_LBUTTONDOWN && app->dialog_overlay) {
                lv_indev_reset(pointer, NULL);
            }
            lv_indev_read(pointer);
        }
        if (msg == WM_LBUTTONUP) {
            POINT point = {(short)LOWORD(data), (short)HIWORD(data)};
            lv_obj_t *target = lv_indev_search_obj(app->screen,
                                                   &(lv_point_t){point.x, point.y});
            if (target && target != app->document &&
                lv_obj_is_clickable(target) &&
                (!app->dialog_overlay || target == app->dialog_overlay ||
                 lv_obj_get_parent(target) == app->dialog_overlay)) {
                lv_obj_send_event(target, LV_EVENT_CLICKED, NULL);
            }
        }
        lv_unlock();
        return result;
    }
    if (msg == WM_KEYDOWN && key == VK_ESCAPE) {
        queue_command(app, DISMISS);
        return 0;
    }
    if (msg == WM_MOUSEWHEEL) {
        lv_lock();
        POINT point = {(short)LOWORD(data), (short)HIWORD(data)};
        ScreenToClient(window, &point);
        if (menu_wheel(app, point.x, point.y, GET_WHEEL_DELTA_WPARAM(key))) {
            lv_unlock();
            return 0;
        }
        lv_obj_t *target = point.x < 264 && app->side ? app->side : app->paper;
        if (app->editor) {
            lv_area_t bounds;
            lv_obj_get_coords(app->editor, &bounds);
            if (point.x >= bounds.x1 && point.x <= bounds.x2) {
                target = app->editor;
            }
        }
        if (target) {
            lv_obj_scroll_by(target, 0, GET_WHEEL_DELTA_WPARAM(key) / 2,
                             LV_ANIM_OFF);
        }
        lv_unlock();
        return 0;
    }
    return CallWindowProcW(app->driver, window, msg, key, data);
}

bool bind_window(VerseApp *app)
{
    app->driver = (WNDPROC)GetWindowLongPtrW(app->window, GWLP_WNDPROC);
    if (!app->driver || !SetPropW(app->window, L"Verse.Owner", app)) {
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    LONG_PTR style = GetWindowLongPtrW(app->window, GWL_STYLE);
    LONG_PTR extended = GetWindowLongPtrW(app->window, GWL_EXSTYLE);
    LONG_PTR updated = style & ~(LONG_PTR)(WS_CAPTION | WS_SYSMENU |
                                             WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    SetLastError(ERROR_SUCCESS);
    LONG_PTR previous = SetWindowLongPtrW(app->window, GWL_STYLE, updated);
    if (previous == 0 && GetLastError() != ERROR_SUCCESS) {
        RemovePropW(app->window, L"Verse.Owner");
        return false;
    }
    if (!SetWindowLongPtrW(app->window, GWLP_WNDPROC,
                           (LONG_PTR)window_proc)) {
        SetWindowLongPtrW(app->window, GWL_STYLE, style);
        SetWindowLongPtrW(app->window, GWL_EXSTYLE, extended);
        RemovePropW(app->window, L"Verse.Owner");
        return false;
    }
    SetWindowLongPtrW(app->window, GWL_EXSTYLE,
                      extended & ~(LONG_PTR)WS_EX_CLIENTEDGE);
    if (!SetWindowPos(app->window, NULL, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                      SWP_NOACTIVATE | SWP_FRAMECHANGED)) {
        SetWindowLongPtrW(app->window, GWLP_WNDPROC,
                          (LONG_PTR)app->driver);
        SetWindowLongPtrW(app->window, GWL_STYLE, style);
        SetWindowLongPtrW(app->window, GWL_EXSTYLE, extended);
        RemovePropW(app->window, L"Verse.Owner");
        return false;
    }
    return true;
}

