#include "shell.h"
#include <string.h>
#include <stdio.h>
#include <wchar.h>

static bool selection(VerseApp *app, size_t *start, size_t *end)
{
    const char *text = note_text(&app->tab->note);
    lv_obj_t *label = lv_textarea_get_label(app->editor);
    uint32_t a = lv_label_get_text_selection_start(label);
    uint32_t b = lv_label_get_text_selection_end(label);
    if (a == b || a == LV_LABEL_TEXT_SELECTION_OFF ||
        b == LV_LABEL_TEXT_SELECTION_OFF) {
        *start = note_offset(text, (int32_t)lv_textarea_get_cursor_pos(app->editor));
        *end = *start;
        return false;
    }
    *start = note_offset(text, (int32_t)LV_MIN(a, b));
    *end = note_offset(text, (int32_t)LV_MAX(a, b));
    return true;
}

static void restore_editor(VerseApp *app)
{
    Note *note = &app->tab->note;
    app->restore = true;
    lv_textarea_clear_selection(app->editor);
    lv_obj_set_hidden(app->format, true);
    lv_textarea_set_text(app->editor, note_text(note));
    lv_textarea_set_cursor_pos(app->editor, note->history[note->index].cursor);
    app->restore = false;
    app->preview = true;
}

static void replace(VerseApp *app, size_t start, size_t end, const char *value)
{
    Note *note = &app->tab->note;
    const char *text = note_text(note);
    size_t size = strlen(value);
    size_t tail = strlen(text + end);
    char changed[NOTE_BYTES];
    if (start + size + tail >= sizeof(changed)) {
        lv_label_set_text(app->status, "修改超出 16 KiB 限制");
        return;
    }
    memcpy(changed, text, start);
    memcpy(changed + start, value, size + 1);
    int32_t cursor = note_length(changed);
    memcpy(changed + start + size, text + end, tail + 1);
    if (note_edit(note, changed, cursor)) {
        restore_editor(app);
    } else {
        lv_label_set_text(app->status, "无法分配编辑历史");
    }
}

static void position_tools(VerseApp *app)
{
    lv_obj_t *area = app->editor;
    if (!lv_textarea_text_is_selected(area)) {
        lv_obj_set_hidden(app->format, true);
        return;
    }
    lv_obj_t *label = lv_textarea_get_label(area);
    lv_point_t point;
    lv_label_get_letter_pos(label, lv_textarea_get_cursor_pos(area), &point);
    lv_area_t bounds;
    lv_obj_get_coords(label, &bounds);
    int32_t x = bounds.x1 + point.x - 100;
    int32_t y = bounds.y1 + point.y - 42;
    lv_obj_set_pos(app->format, LV_CLAMP(5, x, app->width - 210),
                   LV_CLAMP(45, y, app->height - 45));
    lv_obj_set_hidden(app->format, false);
}

static void key_input(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    uint32_t key = lv_event_get_key(event);
    lv_obj_t *area = app->editor;
    lv_obj_t *label = lv_textarea_get_label(area);
    if (key == LV_KEY_BACKSPACE || key == LV_KEY_DEL) {
        size_t start, end;
        if (selection(app, &start, &end)) {
            replace(app, start, end, "");
            lv_event_stop_processing(event);
        }
        return;
    }
    if (key != LV_KEY_LEFT && key != LV_KEY_RIGHT && key != LV_KEY_UP &&
        key != LV_KEY_DOWN && key != LV_KEY_HOME && key != LV_KEY_END) {
        return;
    }
    if (GetAsyncKeyState(VK_SHIFT) >= 0) {
        lv_textarea_clear_selection(area);
        lv_obj_set_hidden(app->format, true);
        return;
    }
    if (!lv_textarea_text_is_selected(area)) {
        app->anchor = (int32_t)lv_textarea_get_cursor_pos(area);
    }
    switch (key) {
        case LV_KEY_LEFT: lv_textarea_cursor_left(area); break;
        case LV_KEY_RIGHT: lv_textarea_cursor_right(area); break;
        case LV_KEY_UP: lv_textarea_cursor_up(area); break;
        case LV_KEY_DOWN: lv_textarea_cursor_down(area); break;
        case LV_KEY_HOME: lv_textarea_set_cursor_pos(area, 0); break;
        default: lv_textarea_set_cursor_pos(area, LV_TEXTAREA_CURSOR_LAST); break;
    }
    int32_t cursor = (int32_t)lv_textarea_get_cursor_pos(area);
    lv_label_set_text_selection_start(label, (uint32_t)LV_MIN(cursor, app->anchor));
    lv_label_set_text_selection_end(label, (uint32_t)LV_MAX(cursor, app->anchor));
    position_tools(app);
    lv_event_stop_processing(event);
}

static void input(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    if (app->restore) {
        return;
    }
    Note *note = &app->tab->note;
    int32_t cursor = (int32_t)lv_textarea_get_cursor_pos(app->editor);
    if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
        lv_obj_t *label = lv_textarea_get_label(app->editor);
        uint32_t start = lv_label_get_text_selection_start(label);
        app->anchor = start == (uint32_t)cursor ?
            (int32_t)lv_label_get_text_selection_end(label) : (int32_t)start;
        position_tools(app);
        return;
    }
    lv_obj_set_hidden(app->format, true);
    if (lv_event_get_code(event) == LV_EVENT_INSERT) {
        note->history[note->index].cursor = cursor;
        const char *insert = lv_event_get_param(event);
        /* Reject the unpaired high surrogate queued before the decoded scalar. */
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, insert, -1, NULL, 0)) {
            lv_textarea_set_insert_replace(app->editor, "");
            return;
        }
        size_t start, end;
        if (selection(app, &start, &end)) {
            replace(app, start, end, *insert == LV_KEY_DEL ? "" : insert);
            lv_textarea_set_insert_replace(app->editor, "");
        } else if (*insert != LV_KEY_DEL &&
                   strlen(note_text(note)) + strlen(insert) >= NOTE_BYTES) {
            lv_textarea_set_insert_replace(app->editor, "");
            lv_label_set_text(app->status, "修改超出 16 KiB 限制");
        }
    } else {
        const char *value = lv_textarea_get_text(app->editor);
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value, -1,
                                 NULL, 0) || !note_edit(note, value, cursor)) {
            restore_editor(app);
            lv_label_set_text(app->status, "无法应用输入");
            app->preview = false;
            return;
        }
        app->preview = true;
    }
}

static bool copy_text(HWND window, const char *text, int size)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, size, NULL, 0);
    HGLOBAL buffer = GlobalAlloc(GMEM_MOVEABLE, ((size_t)length + 1) * 2);
    wchar_t *out = buffer ? GlobalLock(buffer) : NULL;
    bool ok = false;
    if (out) {
        ok = length && MultiByteToWideChar(CP_UTF8, 0, text, size, out, length);
        out[length] = 0;
        GlobalUnlock(buffer);
    }
    if (ok && OpenClipboard(window)) {
        ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, buffer);
        CloseClipboard();
        if (ok) {
            return true;
        }
    }
    GlobalFree(buffer);
    return false;
}

static bool paste_text(HWND window, char *value)
{
    if (!OpenClipboard(window)) {
        return false;
    }
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *src = data ? GlobalLock(data) : NULL;
    int n = 0;
    if (src) {
        size_t limit = GlobalSize(data) / sizeof(wchar_t);
        if (wcsnlen_s(src, limit) < limit) {
            n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, src, -1,
                                    value, NOTE_BYTES, NULL, NULL);
        }
        GlobalUnlock(data);
    }
    CloseClipboard();
    if (!n) {
        return false;
    }
    char *dest = value;
    for (char *p = value; *p; ++p) {
        if (*p != '\r' || p[1] != '\n') {
            *dest++ = *p == '\r' ? '\n' : *p;
        }
    }
    *dest = 0;
    return true;
}

void edit_command(VerseApp *app, Command command)
{
    Note *note = &app->tab->note;
    const char *text = note_text(note);
    size_t start, end;
    bool selected = selection(app, &start, &end);
    char value[NOTE_BYTES];
    if (command == SELECT_ALL) {
        lv_obj_t *label = lv_textarea_get_label(app->editor);
        lv_label_set_text_selection_start(label, 0);
        lv_label_set_text_selection_end(label, (uint32_t)note_length(text));
    } else if (command == PASTE) {
        if (paste_text(app->window, value)) {
            replace(app, start, end, value);
        } else {
            lv_label_set_text(app->status, "无法粘贴，请检查格式和长度");
        }
    } else if (selected && (command == COPY || command == CUT)) {
        if (!copy_text(app->window, text + start, (int)(end - start))) {
            lv_label_set_text(app->status, "无法复制选区");
        } else if (command == CUT) {
            replace(app, start, end, "");
        }
    } else if (selected && command >= BOLD && command <= LINK) {
        static const char *const markers[] = {"**", "*", "~~", "`", "==", "["};
        const char *left = markers[command - BOLD];
        const char *right = command == LINK ? "](https://)" : left;
        size_t a = strlen(left), b = strlen(right);
        bool wrapped = end - start >= a + b && !memcmp(text + start, left, a) &&
                       !memcmp(text + end - b, right, b);
        int n = wrapped ? snprintf(value, sizeof(value), "%.*s",
                                   (int)(end - start - a - b), text + start + a) :
                          snprintf(value, sizeof(value), "%s%.*s%s",
                                   left, (int)(end - start), text + start, right);
        if (n > 0 && n < NOTE_BYTES) {
            replace(app, start, end, value);
            lv_obj_t *label = lv_textarea_get_label(app->editor);
            uint32_t cursor = lv_textarea_get_cursor_pos(app->editor);
            uint32_t length = (uint32_t)note_length(value);
            if (cursor >= length) {
                lv_label_set_text_selection_start(label, cursor - length);
                lv_label_set_text_selection_end(label, cursor);
            }
        }
    }
}

void remember_view(VerseApp *app)
{
    if (app->tab && app->paper) {
        app->tab->scroll = lv_obj_get_scroll_y(app->paper);
    }
    if (app->editor) {
        Note *note = &app->tab->note;
        note->history[note->index].cursor =
            (int32_t)lv_textarea_get_cursor_pos(app->editor);
        app->tab->source_scroll = lv_obj_get_scroll_y(app->editor);
        lv_obj_t *label = lv_textarea_get_label(app->editor);
        app->tab->selected_from = lv_label_get_text_selection_start(label);
        app->tab->selected_to = lv_label_get_text_selection_end(label);
    }
}

void update_preview(VerseApp *app)
{
    app->preview = false;
    Note *note = &app->tab->note;
    if (app->document) {
        verse_markdown_render(app->document, note_text(note), &app->theme,
                              &app->store.fonts);
    }
    bool dirty = note_dirty(note);
    lv_label_set_text(app->marker, dirty ? "●" : "×");
    lv_obj_set_style_text_color(app->marker,
        lv_color_hex(dirty ? app->theme.seal : app->theme.muted), 0);
    lv_label_set_text_fmt(app->status, "%s     ·     %d 字     ·     %s     UTF-8",
        dirty ? "未保存" : note->path[0] ? "已保存" : "未绑定文件",
        (int)note_length(note_text(note)), note->crlf ? "CRLF" : "LF");
}

void show_content(VerseApp *app)
{
    lv_obj_t *editor = app->editor;
    lv_textarea_set_text_selection(editor, true);
    restore_editor(app);
    lv_obj_add_event_cb(editor, key_input, LV_EVENT_KEY | LV_EVENT_PREPROCESS, app);
    lv_obj_add_event_cb(editor, input, LV_EVENT_RELEASED, app);
    lv_obj_add_event_cb(editor, input, LV_EVENT_INSERT, app);
    lv_obj_add_event_cb(editor, input, LV_EVENT_VALUE_CHANGED, app);
    lv_group_focus_obj(editor);
    if (app->tab->selected_from != app->tab->selected_to) {
        lv_obj_t *label = lv_textarea_get_label(editor);
        lv_label_set_text_selection_start(label, app->tab->selected_from);
        lv_label_set_text_selection_end(label, app->tab->selected_to);
    }
}
