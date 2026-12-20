#include "shell.h"
#include "paper.h"
#include <stdio.h>
#include <string.h>

static AetherMarkdownRevision *current(VerseApp *app)
{
    AetherMarkdownDocument *note = app->tab->note;
    return &note->history[note->index];
}

static void select_stop(VerseApp *app, int index, bool extend)
{
    AetherMarkdownRevision *rev = current(app);
    rev->cursor = app->map->stops[index].pos;
    if (!extend) {
        rev->anchor = rev->cursor;
    }
    lv_obj_invalidate(app->document);
    paper_blink_reset(app);
    app->reveal = true;
    paper_reveal(app);
}

static bool change(VerseApp *app, int first, int last, const char *value)
{
    if (!aether_markdown_document_replace(app->tab->note, first, last, value)) {
        lv_label_set_text(app->status, "无法更改正文，请检查 16 KiB 限制");
        return false;
    }
    app->goal_x = -1;
    paper_blink_reset(app);
    app->reveal = true;
    app->preview = true;
    return true;
}

static bool protected_gap(const char *text, int from, int to)
{
    const char *p = text + aether_markdown_document_offset(text, from);
    const char *end = text + aether_markdown_document_offset(text, to);
    for (; p < end; ++p) {
        if (p[0] == '|' || !strncmp(p, "```", 3)) {
            return true;
        }
    }
    return false;
}

/* The two sides of hidden markup have different affinities. Removing a
 * visible letter should not remove the closing ** or the following LF. */
static void erase(VerseApp *app, int index, bool back)
{
    PaperMap *map = app->map;
    AetherMarkdownRevision *rev = current(app);
    int first = LV_MIN(rev->cursor, rev->anchor);
    int last = LV_MAX(rev->cursor, rev->anchor);
    if (first == last) {
        int i = back ? index - 1 : index;
        if (i < 0 || i + 1 >= map->used) {
            return;
        }
        PaperStop *stop = &map->stops[i];
        first = stop->pos;
        last = map->stops[i + 1].pos;
        if (stop->letter) {
            last = first + 1;
        } else if (protected_gap(rev->text, first, last)) {
            return;
        } else if (back && last > first + 1) {
            ++first;
        }
    }
    change(app, first, last, "");
}

void commit_input(VerseApp *app, const char *utf8)
{
    if (app->editor) {
        source_commit(app, utf8);
        return;
    }
    AetherMarkdownRevision *rev = current(app);
    int from = LV_MIN(rev->cursor, rev->anchor);
    int to = LV_MAX(rev->cursor, rev->anchor);
    change(app, from, to, utf8);
}

static void character(VerseApp *app, wchar_t ch)
{
    if (IS_HIGH_SURROGATE(ch)) {
        app->surrogate = ch;
        return;
    }
    wchar_t input[] = {app->surrogate, ch, 0};
    app->surrogate = 0;
    if (ch < 32 || ch == 127) {
        return;
    }
    char value[5];
    int first = IS_LOW_SURROGATE(ch) && input[0] ? 0 : 1;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, input + first, -1,
                            value, sizeof(value), NULL, NULL)) {
        commit_input(app, value);
    }
}

static bool navigate(VerseApp *app, WPARAM key)
{
    PaperMap *map = app->map;
    AetherMarkdownRevision *rev = current(app);
    int i = paper_index(map, rev->cursor);
    PaperStop *at = &map->stops[i];
    bool extend = GetKeyState(VK_SHIFT) < 0;
    if (key == VK_UP || key == VK_DOWN) {
        if (app->goal_x < 0) {
            app->goal_x = at->x;
        }
        int step = key == VK_UP ? -1 : 1;
        while (i >= 0 && i < map->used && map->stops[i].y == at->y) {
            i += step;
        }
        if (i < 0 || i == map->used) {
            return true;
        }
        PaperStop *target = &map->stops[i];
        i = paper_nearest(map, app->goal_x, target->y + target->height / 2);
    } else {
        app->goal_x = -1;
        switch (key) {
            case VK_LEFT:
            case VK_RIGHT:
                if (!extend && rev->anchor != rev->cursor) {
                    int anchor = paper_index(map, rev->anchor);
                    i = key == VK_LEFT ? LV_MIN(i, anchor) : LV_MAX(i, anchor);
                } else {
                    i += key == VK_LEFT ? -1 : 1;
                }
                break;
            case VK_HOME:
            case VK_END: {
                int step = key == VK_HOME ? -1 : 1;
                while (i + step >= 0 && i + step < map->used &&
                       (GetKeyState(VK_CONTROL) < 0 || map->stops[i + step].y == at->y)) {
                    i += step;
                }
                break;
            }
            case VK_RETURN: commit_input(app, "\n"); return true;
            case VK_BACK:
            case VK_DELETE: erase(app, i, key == VK_BACK); return true;
            case VK_ESCAPE:
                app->table_tools_open = app->table_click_pending = false;
                table_toolbar_update(app);
                extend = false;
                break;
            default: return false;
        }
    }
    select_stop(app, LV_CLAMP(0, i, map->used - 1), extend);
    return true;
}

static bool inside(lv_obj_t *obj, int x, int y)
{
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    return x >= area.x1 && x <= area.x2 && y >= area.y1 && y <= area.y2;
}

static lv_obj_t *task_checkbox_at(lv_obj_t *parent, int x, int y)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t *child = lv_obj_get_child(parent, (int32_t)i);
        if (lv_obj_get_user_flag(child, 0) && inside(child, x, y)) {
            return child;
        }
        lv_obj_t *nested = task_checkbox_at(child, x, y);
        if (nested) {
            return nested;
        }
    }
    return NULL;
}

static void position_format_bar(VerseApp *app)
{
    lv_obj_t *bar = app->format;
    const AetherMarkdownRevision *rev = current(app);
    lv_obj_set_hidden(bar, true);
    if (app->dragging || rev->anchor == rev->cursor) {
        return;
    }
    const PaperMap *map = app->map;
    const PaperStop *first = &map->stops[paper_index(map, LV_MIN(rev->anchor,
                                                               rev->cursor))];
    const PaperStop *last = &map->stops[paper_index(map, LV_MAX(rev->anchor,
                                                              rev->cursor))];
    if (first == last || first->y != last->y) {
        return;
    }
    lv_area_t doc, view;
    lv_obj_get_coords(app->document, &doc);
    lv_obj_get_coords(app->paper, &view);
    int32_t width = lv_obj_get_style_width(bar, LV_PART_MAIN);
    int32_t height = lv_obj_get_style_height(bar, LV_PART_MAIN);
    if (width + 8 > lv_area_get_width(&view)) {
        return;
    }
    int32_t anchor = doc.y1 + first->y;
    if (anchor < view.y1 || anchor > view.y2) {
        return;
    }
    /* The visible glyph is drawn at the line origin. Keep the panel above
     * the glyph box, with a stable gap after the document has scrolled. */
    int32_t y = anchor - height - 8;
    if (y < view.y1 + 4) {
        y = anchor + first->height + 6;
    }
    if (y + height > view.y2 - 3) {
        return;
    }
    int32_t x = doc.x1 + (first->x + last->x - width) / 2;
    lv_obj_set_floating(bar, true);
    lv_obj_move_foreground(bar);
    lv_obj_set_pos(bar, LV_CLAMP(view.x1 + 4, x, view.x2 - width - 3), y);
    lv_obj_set_hidden(bar, false);
}

static bool pointer(VerseApp *app, UINT msg, WPARAM key, LPARAM data)
{
    int x = (short)LOWORD(data), y = (short)HIWORD(data);
    if (msg == WM_LBUTTONDOWN) {
        lv_obj_t *target = lv_indev_search_obj(app->screen,
                                               &(lv_point_t){x, y});
        if (target && target != app->document && lv_obj_is_clickable(target)) {
            return false;
        }
        if (!inside(app->paper, x, y) ||
            (!lv_obj_is_hidden(app->format) && inside(app->format, x, y))) {
            return false;
        }
        if (app->table_toolbar && inside(app->table_toolbar, x, y)) {
            return false;
        }
        for (uint32_t i = 0; i < lv_obj_get_child_count(app->document); ++i) {
            lv_obj_t *child = lv_obj_get_child(app->document, (int32_t)i);
            if (lv_obj_check_type(child, &lv_table_class) && inside(child, x, y)) {
                return false;
            }
        }
        app->table_tools_open = app->table_click_pending = false;
        table_toolbar_update(app);
        if (!app->map->used) {
            return false;
        }
        app->dragging = true;
        app->goal_x = -1;
    } else if (!app->dragging) {
        return false;
    }
    lv_area_t doc;
    lv_obj_get_coords(app->document, &doc);
    int hit = paper_nearest(app->map, x - doc.x1, y - doc.y1);
    select_stop(app, hit, msg != WM_LBUTTONDOWN || (key & MK_SHIFT));
    app->dragging = msg != WM_LBUTTONUP;
    position_format_bar(app);
    if (!app->dragging) {
        table_toolbar_update(app);
    }
    return true;
}

bool paper_task_pointer(VerseApp *app, unsigned int msg, intptr_t data)
{
    if (!app || (msg != WM_LBUTTONDOWN && msg != WM_LBUTTONUP) ||
        !app->document || app->editor || app->read_only) {
        return false;
    }
    lv_lock();
    lv_obj_t *target = task_checkbox_at(app->document,
                                        (short)LOWORD(data),
                                        (short)HIWORD(data));
    if (!target) {
        lv_unlock();
        return false;
    }
    if (msg == WM_LBUTTONDOWN) {
        app->pressed_task_checkbox = target;
        lv_obj_add_state(target, LV_STATE_PRESSED);
    } else if (app->pressed_task_checkbox == target) {
        app->pressed_task_checkbox = NULL;
        lv_obj_remove_state(target, LV_STATE_PRESSED);
        paper_toggle_task(app, target);
    }
    lv_unlock();
    return true;
}

bool paper_message(VerseApp *app, UINT msg, WPARAM key, LPARAM data)
{
    if (msg != WM_CHAR && msg != WM_KEYDOWN && msg != WM_LBUTTONDOWN &&
        msg != WM_MOUSEMOVE && msg != WM_LBUTTONUP && msg != WM_CAPTURECHANGED) {
        return false;
    }
    bool handled = false;
    lv_lock();
    if (msg == WM_CAPTURECHANGED) {
        app->dragging = false;
        app->pressed_task_checkbox = NULL;
    } else if (!app->transition && !app->menu && !app->read_only &&
               !app->paragraph_popup && !app->dialog_overlay &&
               app->document && !app->editor) {
        if (app->preview && msg != WM_CHAR) {
            update_preview(app);
        }
        if (app->map->used || msg == WM_LBUTTONDOWN || msg == WM_CHAR) {
            if (msg == WM_CHAR) {
                character(app, (wchar_t)key);
                handled = true;
            } else if (msg == WM_KEYDOWN) {
                handled = (key == VK_ESCAPE && !lv_obj_is_hidden(app->format)) ||
                          navigate(app, key);
            } else {
                handled = pointer(app, msg, key, data);
            }
            if (handled && (msg == WM_KEYDOWN || msg == WM_CHAR)) {
                lv_obj_set_hidden(app->format, true);
            }
        }
    }
    lv_unlock();
    if (handled && msg == WM_LBUTTONDOWN) {
        SetCapture(app->window);
    } else if (msg == WM_LBUTTONUP && GetCapture() == app->window) {
        ReleaseCapture();
    }
    return handled;
}

void paper_command(VerseApp *app, Command command)
{
    AetherMarkdownRevision *rev = current(app);
    if (command == LINE_ENDING) {
        if (verse_application_toggle_crlf(&app->application)) {
            app->refresh = true;
        }
        return;
    }
    if (command == DELETE_SELECTION) {
        int first = LV_MIN(rev->anchor, rev->cursor);
        int last = LV_MAX(rev->anchor, rev->cursor);
        if (first != last) {
            (void)change(app, first, last, "");
        }
        return;
    }
    int first = LV_MIN(rev->anchor, rev->cursor);
    int last = LV_MAX(rev->anchor, rev->cursor);
    char value[AETHER_MARKDOWN_BYTES];
    if (command == SELECT_ALL) {
        rev->anchor = 0;
        rev->cursor = aether_markdown_document_length(rev->text);
        paper_blink_reset(app);
        lv_obj_invalidate(app->document);
    } else if (command == PASTE) {
        if (paste_text(app->window, value)) {
            commit_input(app, value);
        } else {
            lv_label_set_text(app->status, "无法粘贴，请检查格式和长度");
        }
    } else if (first != last) {
        size_t a = aether_markdown_document_offset(rev->text, first);
        size_t b = aether_markdown_document_offset(rev->text, last);
        if (command == CUT || command == COPY) {
            if (!copy_text(app->window, rev->text + a, (int)(b - a))) {
                lv_label_set_text(app->status, "无法复制选区");
            } else if (command == CUT) {
                change(app, first, last, "");
            }
        } else if (command >= BOLD && command <= LINK) {
            if (memchr(rev->text + a, '\n', b - a)) {
                lv_label_set_text(app->status, "请在同一段内设置行内格式");
                return;
            }
            static const char *const marks[] = {"**", "*", "~~", "`", "==", "["};
            const char *left = marks[command - BOLD];
            const char *right = command == LINK ? "](https://)" : left;
            size_t l = strlen(left), r = strlen(right);
            bool wrapped = b - a >= l + r && !memcmp(rev->text + a, left, l) &&
                           !memcmp(rev->text + b - r, right, r);
            int n = wrapped ? snprintf(value, sizeof(value), "%.*s",
                                       (int)(b - a - l - r), rev->text + a + l) :
                              snprintf(value, sizeof(value), "%s%.*s%s", left,
                                       (int)(b - a), rev->text + a, right);
            if (n > 0 && n < AETHER_MARKDOWN_BYTES && change(app, first, last, value)) {
                current(app)->anchor = first;
            }
        }
    }
    lv_obj_set_hidden(app->format, true);
}
