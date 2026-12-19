#include "shell.h"
#include <string.h>
#include <stdio.h>
#include <wchar.h>
/* Half-open character ranges throughout the UI, including LF and blank lines. */
typedef struct SourceRange { int32_t first, last; } SourceRange;

static int32_t caret(VerseApp *app)
{
    return (int32_t)lv_textarea_get_cursor_pos(app->editor);
}

static int32_t document_length(VerseApp *app) {
    return aether_markdown_document_length(aether_markdown_document_text(app->tab->note)); }

static SourceRange selection(VerseApp *app)
{
    lv_obj_t *label = lv_textarea_get_label(app->editor);
    uint32_t a = lv_label_get_text_selection_start(label);
    uint32_t b = lv_label_get_text_selection_end(label);
    if (a == b || a == LV_LABEL_TEXT_SELECTION_OFF || b == LV_LABEL_TEXT_SELECTION_OFF ||
        LV_MAX(a, b) > (uint32_t)document_length(app)) {
        int32_t cursor = caret(app);
        return (SourceRange){cursor, cursor};
    }
    return (SourceRange){(int32_t)LV_MIN(a, b), (int32_t)LV_MAX(a, b)};
}

static void select_to(VerseApp *app, int32_t anchor, bool tools)
{
    int32_t cursor = caret(app);
    app->anchor = anchor;
    if (cursor == anchor) {
        lv_textarea_clear_selection(app->editor);
        lv_obj_set_hidden(app->format, true);
        return;
    }
    lv_obj_t *label = lv_textarea_get_label(app->editor);
    lv_label_set_text_selection_start(label, (uint32_t)LV_MIN(cursor, anchor));
    lv_label_set_text_selection_end(label, (uint32_t)LV_MAX(cursor, anchor));
    lv_obj_set_hidden(app->format, !tools);
    if (tools) {
        lv_point_t point;
        lv_label_get_letter_pos(label, (uint32_t)cursor, &point);
        lv_area_t bounds;
        lv_obj_get_coords(label, &bounds);
        int32_t x = bounds.x1 + point.x - 100;
        int32_t y = bounds.y1 + point.y - 42;
        lv_obj_set_pos(app->format, LV_CLAMP(5, x, app->width - 210),
                       LV_CLAMP(45, y, app->height - 45));
    }
}

static void restore_editor(VerseApp *app, int32_t scroll)
{
    AetherMarkdownDocument *note = app->tab->note;
    const char *text = aether_markdown_document_text(note);
    int32_t length = aether_markdown_document_length(text);
    int32_t cursor = LV_CLAMP(0, note->history[note->index].cursor, length);
    app->restore = true;
    lv_textarea_set_text(app->editor, text ? text : "");
    /* set_text schedules a scroll to EOF. Cancel it before revealing the real caret. */
    lv_obj_scroll_to(app->editor, 0, scroll, LV_ANIM_OFF);
    lv_textarea_set_cursor_pos(app->editor, cursor);
    select_to(app, cursor, false);
    app->restore = false;
    app->preview = true;
}

static bool replace(VerseApp *app, SourceRange range, const char *value)
{
    AetherMarkdownDocument *note = app->tab->note;
    AetherMarkdownRevision *before = &note->history[note->index];
    before->cursor = caret(app);
    before->anchor = before->cursor == range.first ? range.last : range.first;
    if (!aether_markdown_document_replace(note, range.first, range.last, value)) {
        lv_label_set_text(app->status, "无法修改，请检查 16 KiB 限制");
        return false;
    }
    restore_editor(app, lv_obj_get_scroll_y(app->editor));
    return true;
}

static bool valid_commit(const char *utf8)
{
    return utf8 && *utf8 &&
           MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0) > 0;
}

static void commit_text(VerseApp *app, SourceRange range, const char *utf8)
{
    if (!strchr(utf8, '\r')) {
        replace(app, range, utf8);
        return;
    }
    char normalized[AETHER_MARKDOWN_BYTES];
    size_t n = 0;
    for (; *utf8; ++utf8) {
        if (*utf8 == '\r' && utf8[1] == '\n') {
            continue;
        }
        if (n == sizeof(normalized) - 1) {
            lv_label_set_text(app->status, "修改超出 16 KiB 限制");
            return;
        }
        normalized[n++] = *utf8 == '\r' ? '\n' : *utf8;
    }
    normalized[n] = 0;
    replace(app, range, normalized);
}

void source_commit(VerseApp *app, const char *utf8)
{
    if (app->editor && !app->restore && valid_commit(utf8)) {
        commit_text(app, selection(app), utf8);
    }
}

static void key_input(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    uint32_t key = lv_event_get_key(event);
    lv_obj_t *area = app->editor;
    if (key == LV_KEY_BACKSPACE || key == LV_KEY_DEL) {
        SourceRange range = selection(app);
        /* Native forward delete advances the caret before reporting INSERT. */
        if (range.first == range.last && key == LV_KEY_DEL &&
            range.last < document_length(app)) {
            ++range.last;
        }
        if (range.first != range.last) {
            lv_event_stop_processing(event);
            replace(app, range, "");
        }
        return;
    }
    if (key != LV_KEY_LEFT && key != LV_KEY_RIGHT && key != LV_KEY_UP &&
        key != LV_KEY_DOWN && key != LV_KEY_HOME && key != LV_KEY_END) {
        return;
    }
    lv_event_stop_processing(event);
    bool shift = GetAsyncKeyState(VK_SHIFT) < 0;
    SourceRange range = selection(app);
    int32_t cursor = caret(app);
    int32_t anchor = cursor == range.first ? range.last : range.first;
    if (!shift && range.first != range.last && (key == LV_KEY_LEFT || key == LV_KEY_RIGHT)) {
        lv_textarea_set_cursor_pos(area, key == LV_KEY_LEFT ? range.first : range.last);
    } else {
        switch (key) {
            case LV_KEY_LEFT: lv_textarea_cursor_left(area); break;
            case LV_KEY_RIGHT: lv_textarea_cursor_right(area); break;
            case LV_KEY_UP: lv_textarea_cursor_up(area); break;
            case LV_KEY_DOWN: lv_textarea_cursor_down(area); break;
            case LV_KEY_HOME: lv_textarea_set_cursor_pos(area, 0); break;
            default:
                lv_textarea_set_cursor_pos(area, document_length(app));
                break;
        }
    }
    select_to(app, shift ? anchor : caret(app), true);
}

static void pointer_input(lv_event_t *event)
{
    lv_indev_t *device = lv_event_get_indev(event);
    if (!device || lv_indev_get_type(device) != LV_INDEV_TYPE_POINTER) {
        return;
    }
    VerseApp *app = lv_event_get_user_data(event);
    lv_obj_t *area = app->editor;
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED) {
        /* A vertical selection drag must not also pan the text underneath it. */
        lv_obj_set_scroll_dir(area, LV_DIR_NONE);
        lv_obj_stop_scroll_anim(area);
    } else if (lv_obj_get_scroll_dir(area) != LV_DIR_NONE) {
        return;
    }
    bool done = code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST;
    if (done) {
        lv_obj_set_scroll_dir(area, LV_DIR_ALL);
    }
    /* LVGL updates its native selection only on PRESSING, not on button-up.
     * Hit-test the final sample too, including drags starting on blank lines. */
    lv_obj_t *label = lv_textarea_get_label(area);
    lv_area_t bounds;
    lv_obj_get_coords(label, &bounds);
    lv_point_t point;
    lv_indev_get_point(device, &point);
    point.x = LV_CLAMP(bounds.x1, point.x, bounds.x2) - bounds.x1;
    point.y -= bounds.y1;
    uint32_t pos = lv_label_get_letter_on(label, &point, true);
    if (code == LV_EVENT_PRESSING && pos == lv_textarea_get_cursor_pos(area)) {
        return;
    }
    lv_textarea_set_cursor_pos(area, (int32_t)pos);
    select_to(app, code == LV_EVENT_PRESSED ? caret(app) : app->anchor, done);
}

static void input(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    if (app->restore) {
        return;
    }
    AetherMarkdownDocument *note = app->tab->note;
    int32_t cursor = caret(app);
    if (lv_event_get_code(event) == LV_EVENT_INSERT) {
        const char *insert = lv_event_get_param(event);
        /* The Windows driver queues a lone high surrogate before the scalar. */
        if (!valid_commit(insert)) {
            lv_textarea_set_insert_replace(app->editor, "");
            return;
        }
        SourceRange range = selection(app);
        bool deletion = insert[0] == LV_KEY_DEL && !insert[1];
        if (range.first != range.last || strchr(insert, '\r')) {
            if (deletion) {
                replace(app, range, "");
            } else {
                commit_text(app, range, insert);
            }
            lv_textarea_set_insert_replace(app->editor, "");
        } else if (!deletion && strlen(insert) >=
                   AETHER_MARKDOWN_BYTES - strlen(aether_markdown_document_text(note))) {
            lv_textarea_set_insert_replace(app->editor, "");
            lv_label_set_text(app->status, "修改超出 16 KiB 限制");
        } else {
            /* Ordinary typing is applied by LVGL, then recorded once below. */
            note->history[note->index].cursor = cursor;
            note->history[note->index].anchor = cursor;
        }
        return;
    }
    const char *value = lv_textarea_get_text(app->editor);
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value, -1, NULL, 0) ||
        !aether_markdown_document_edit(note, value, cursor)) {
        restore_editor(app, lv_obj_get_scroll_y(app->editor));
        lv_label_set_text(app->status, "无法应用输入");
        return;
    }
    select_to(app, cursor, false);
    app->preview = true;
}
bool copy_text(HWND window, const char *text, int size)
{
    if (size <= 0) {
        return false;
    }
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, size, NULL, 0);
    if (!length) {
        return false;
    }
    size_t lines = 0;
    for (int i = 0; i < size; ++i) {
        if (text[i] == '\n') {
            ++lines;
        }
    }
    size_t count = (size_t)length + lines;
    HGLOBAL buffer = GlobalAlloc(GMEM_MOVEABLE, (count + 1) * sizeof(wchar_t));
    wchar_t *out = buffer ? GlobalLock(buffer) : NULL;
    if (!out) {
        if (buffer) {
            GlobalFree(buffer);
        }
        return false;
    }
    bool ok = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, size,
                                  out, length) == length;
    if (ok) {
        /* CF_UNICODETEXT uses CRLF; the note always uses LF. */
        out[count] = 0;
        while (count > (size_t)length) {
            wchar_t ch = out[--length];
            out[--count] = ch;
            if (ch == L'\n') {
                out[--count] = L'\r';
            }
        }
    }
    GlobalUnlock(buffer);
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

bool paste_text(HWND window, char *value)
{
    if (!OpenClipboard(window)) {
        return false;
    }
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *src = data ? GlobalLock(data) : NULL;
    int n = 0;
    if (src) {
        size_t limit = GlobalSize(data) / sizeof(wchar_t);
        /* Normalize before enforcing AETHER_MARKDOWN_BYTES: CRLF may exceed it
         * on the clipboard. */
        wchar_t normalized[AETHER_MARKDOWN_BYTES];
        size_t used = 0;
        for (size_t i = 0; i < limit && used < AETHER_MARKDOWN_BYTES; ++i) {
            if (!src[i]) {
                normalized[used] = 0;
                n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, normalized, -1,
                                        value, AETHER_MARKDOWN_BYTES, NULL, NULL);
                break;
            }
            if (src[i] == L'\r' && i + 1 < limit && src[i + 1] == L'\n') {
                continue;
            }
            normalized[used++] = src[i] == L'\r' ? L'\n' : src[i];
        }
        GlobalUnlock(data);
    }
    CloseClipboard();
    return n > 1;
}

static int32_t scalar_prefix(const char *text, size_t bytes)
{
    int32_t count = 0;
    for (size_t i = 0; i < bytes; ++i)
        count += (text[i] & 0xc0) != 0x80;
    return count;
}

static bool move_line(VerseApp *app, bool down)
{
    const char *text = aether_markdown_document_text(app->tab->note);
    int32_t cursor = caret(app);
    size_t byte_cursor = aether_markdown_document_offset(text, cursor);
    size_t start = byte_cursor;
    size_t end = byte_cursor;
    while (start && text[start - 1] != '\n') --start;
    while (text[end] && text[end] != '\n') ++end;
    if (text[end] == '\n') ++end;
    size_t other_start;
    size_t other_end;
    if (down) {
        if (!text[end]) return false;
        other_start = end;
        other_end = end;
        while (text[other_end] && text[other_end] != '\n') ++other_end;
        if (text[other_end] == '\n') ++other_end;
    } else {
        if (!start) return false;
        other_end = start;
        other_start = start - 1;
        while (other_start && text[other_start - 1] != '\n') --other_start;
    }
    char value[AETHER_MARKDOWN_BYTES];
    size_t first = down ? start : other_start;
    size_t last = down ? other_end : end;
    size_t current = end - start;
    size_t other = down ? other_end - end : start - other_start;
    if (last - first + 1 >= sizeof(value)) return false;
    memcpy(value, text + first + (down ? current : 0), down ? other : current);
    memcpy(value + (down ? other : current), text + first +
           (down ? 0 : current), down ? current : other);
    value[other + current] = 0;
    return replace(app, (SourceRange){scalar_prefix(text, first),
                                      scalar_prefix(text, last)}, value);
}

void edit_command(VerseApp *app, Command command)
{
    AetherMarkdownDocument *note = app->tab->note;
    const char *text = aether_markdown_document_text(note);
    SourceRange range = selection(app);
    char value[AETHER_MARKDOWN_BYTES];
    if (command == MOVE_UP || command == MOVE_DOWN) {
        (void)move_line(app, command == MOVE_DOWN);
        return;
    }
    if (command == DELETE_SELECTION) {
        if (range.first != range.last) {
            (void)replace(app, range, "");
        }
        return;
    }
    if (command == LINE_ENDING) {
        if (verse_application_toggle_crlf(&app->application)) {
            app->refresh = true;
        }
        return;
    }
    if (command == SELECT_ALL) {
        lv_textarea_set_cursor_pos(app->editor, aether_markdown_document_length(text));
        select_to(app, 0, true);
        return;
    }
    if (command == PASTE) {
        if (paste_text(app->window, value)) {
            replace(app, range, value);
        } else {
            lv_label_set_text(app->status, "无法粘贴，请检查格式和长度");
        }
        return;
    }
    if (range.first == range.last) {
        return;
    }
    size_t start = aether_markdown_document_offset(text, range.first);
    size_t end = aether_markdown_document_offset(text, range.last);
    if (command == COPY || command == CUT) {
        if (!copy_text(app->window, text + start, (int)(end - start))) {
            lv_label_set_text(app->status, "无法复制选区");
        } else if (command == CUT) {
            replace(app, range, "");
        }
    } else if (command >= BOLD && command <= LINK) {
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
        if (n < 0 || n >= AETHER_MARKDOWN_BYTES) {
            lv_label_set_text(app->status, "修改超出 16 KiB 限制");
        } else if (replace(app, range, value)) {
            select_to(app, range.first, true);
        }
    }
}

void remember_view(VerseApp *app)
{
    if (app->tab && app->paper) {
        app->tab->scroll = lv_obj_get_scroll_y(app->paper);
    }
    if (app->tab && !app->editor) {
        AetherMarkdownDocument *note = app->tab->note;
        AetherMarkdownRevision *rev = &note->history[note->index];
        app->tab->selected_from = (uint32_t)rev->anchor;
        app->tab->selected_to = (uint32_t)rev->cursor;
    }
    if (app->tab && app->editor) {
        AetherMarkdownDocument *note = app->tab->note;
        note->history[note->index].cursor = caret(app);
        lv_point_t scroll;
        lv_obj_get_scroll_end(app->editor, &scroll);
        app->tab->source_scroll = scroll.y;
        SourceRange range = selection(app);
        app->tab->selected_from = (uint32_t)range.first;
        app->tab->selected_to = (uint32_t)range.last;
        note->history[note->index].anchor = caret(app) == range.first ?
            range.last : range.first;
    }
}

void update_preview(VerseApp *app)
{
    app->preview = false;
    AetherMarkdownDocument *note = app->tab->note;
    if (app->document) {
        paper_render(app);
    }
    bool dirty = aether_markdown_document_dirty(note);
    lv_label_set_text(app->marker, dirty ? "●" : "×");
    lv_obj_set_style_text_color(app->marker,
        lv_color_hex(dirty ? app->theme.seal : app->theme.muted), 0);
    update_status(app);
}

void show_content(VerseApp *app)
{
    lv_obj_t *editor = app->editor;
    lv_textarea_set_text_selection(editor, true);
    lv_textarea_set_cursor_click_pos(editor, false);
    lv_obj_set_press_lock(editor, true);
    lv_obj_t *label = lv_textarea_get_label(editor);
    lv_obj_set_style_bg_color(label, lv_color_hex(app->theme.selection), LV_PART_SELECTED);
    lv_obj_set_style_text_color(label, lv_color_hex(app->theme.ink), LV_PART_SELECTED);
    restore_editor(app, app->tab->source_scroll);
    lv_obj_add_event_cb(editor, key_input, LV_EVENT_KEY | LV_EVENT_PREPROCESS, app);
    lv_obj_add_event_cb(editor, pointer_input, LV_EVENT_PRESSED, app);
    lv_obj_add_event_cb(editor, pointer_input, LV_EVENT_PRESSING, app);
    lv_obj_add_event_cb(editor, pointer_input, LV_EVENT_RELEASED, app);
    lv_obj_add_event_cb(editor, pointer_input, LV_EVENT_PRESS_LOST, app);
    lv_obj_add_event_cb(editor, input, LV_EVENT_INSERT, app);
    lv_obj_add_event_cb(editor, input, LV_EVENT_VALUE_CHANGED, app);
    lv_group_focus_obj(editor);
    uint32_t a = app->tab->selected_from, b = app->tab->selected_to;
    uint32_t cursor = lv_textarea_get_cursor_pos(editor);
    if (a != b && LV_MAX(a, b) <= (uint32_t)document_length(app) &&
        (cursor == a || cursor == b)) {
        select_to(app, (int32_t)(cursor == a ? b : a), false);
    }
}
