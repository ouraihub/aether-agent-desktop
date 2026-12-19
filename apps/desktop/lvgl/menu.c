#include "menu_catalog.h"

#include <wchar.h>

#define MENU_ROW 27
#define MENU_PAD 5
#define MENU_TOP 43
#define MENU_WIDTH 200
#define MENU_OVERLAP 8
#define MENU_GAP 11
#define CODE_HEIGHT (VERSE_CODE_COUNT * MENU_ROW + 2 * MENU_PAD + 2)

static int px(const VerseApp *app, int logical)
{
    return (logical * app->menu_dpi + 48) / 96;
}

static lv_obj_t *menu_box(lv_obj_t *parent, int x, int y, int width,
                          int height, const VerseTheme *theme)
{
    lv_obj_t *box = shell_panel(parent, width, height);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_clickable(box, true);
    shell_fill(box, theme->raised, 11);
    shell_lift(box, theme, 24);
    return box;
}

static void activate(lv_obj_t *row, const VerseTheme *theme, bool enabled)
{
    lv_obj_set_style_bg_color(row, lv_color_hex(theme->accent), 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(theme->accent), LV_STATE_HOVERED);
    lv_obj_set_style_bg_opa(row, enabled ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_STATE_HOVERED);
    uint32_t color = enabled ? theme->accent_ink : theme->ink;
    lv_obj_set_style_text_color(lv_obj_get_child(row, 0), lv_color_hex(color), 0);
    color = enabled ? theme->accent_ink : theme->muted;
    lv_obj_set_style_text_color(lv_obj_get_child(row, 1), lv_color_hex(color), 0);
}

static bool available(const VerseApp *app, Command action)
{
    switch (action) {
        case INSERT_TABLE: return app->tab && !app->read_only;
        case UNAVAILABLE: case REOPEN_ENCODING: case EXPORT_FILE:
        case COPY_AS: case SELECT_MENU: return false;
        case NEW_WINDOW: return true;
        case VERSION_HISTORY: case IMPORT_FILE:
            return app->tab != NULL;
        case PRINT_FILE: return app->tab && app->tab->note->path[0];
        case PREFERENCES: return true;
        case CLEAR_RECENT: return app->recent_count != 0;
        case QUICK_OPEN: return app->folder.count || app->recent_count;
        case REOPEN_CLOSED: return app->closed_path[0] != 0;
        case SAVE_ALL: return app->count != 0;
        case RENAME_FILE: case REVEAL_FILE: case COPY_PATH:
            return app->tab && app->tab->note->path[0];
        case FILE_PROPERTIES: return app->tab != NULL;
        default: break;
    }
    if (action == UNDO || action == REDO) {
        return app->tab && (action == UNDO ? app->tab->note->index > 0 :
                          app->tab->note->index < app->tab->note->last);
    }
    return app->tab || (action != SAVE_FILE && action != SAVE_AS &&
        action != CLOSE_TAB && action != TOGGLE_SOURCE && action != TOGGLE_SPLIT &&
        action != STATUS_FOCUS && !(action >= COPY && action <= CLEAR_STYLE) &&
        !(action >= PARAGRAPH && action <= NUMBERED));
}

static lv_obj_t *menu_row(VerseApp *app, lv_obj_t *box, const MenuItem *item,
                          int width, int y, bool checked, bool enabled)
{
    lv_obj_t *row = shell_button(box, enabled ? item->action : NONE,
                                 width - 2 * px(app, MENU_PAD) - 2,
                                 px(app, MENU_ROW));
    lv_obj_set_pos(row, px(app, MENU_PAD), y);
    if (!enabled) {
        lv_obj_set_disabled(row, true);
    }
    const VerseTheme *t = &app->theme;
    bool large = app->menu_dpi >= 116;
    const VerseFonts *fonts = &app->store.fonts;
    lv_obj_t *name = shell_label(row, item->name, large ? fonts->body : fonts->ui,
                                  enabled ? t->ink : t->muted);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, px(app, 24), 0);
    if (item->action >= RECENT_ID) {
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(name, width - px(app, 50));
    }
    if (item->key) {
        lv_obj_t *key = shell_label(row, item->key,
                                     large ? fonts->ui : fonts->caption,
                                     t->muted);
        lv_obj_align(key, LV_ALIGN_RIGHT_MID, -px(app, 9), 0);
    }
    if (checked) {
        lv_obj_t *check = shell_label(row, LV_SYMBOL_OK, &lv_font_montserrat_16,
                                       t->accent);
        lv_obj_align(check, LV_ALIGN_LEFT_MID, 5, 0);
    }
    return row;
}

static lv_obj_t *menu_item(VerseApp *app, lv_obj_t *box, const MenuItem *item,
                           int width, int y, bool checked)
{
    return menu_row(app, box, item, width, y, checked,
                    available(app, item->action));
}

static void separator(lv_obj_t *box, int width, int y, const VerseTheme *theme)
{
    lv_obj_t *line = shell_panel(box, width - 28, 1);
    lv_obj_set_pos(line, 13, y + 5);
    shell_fill(line, theme->line, 0);
}

static int flyout_y(VerseApp *app, int row_y, int height)
{
    return LV_CLAMP(8, row_y - px(app, MENU_PAD), app->height - height - 8);
}

static int list_height(const VerseApp *app, const MenuItem *items, int count)
{
    int height = 2 * px(app, MENU_PAD) + 2;
    for (int i = 0; i < count; ++i) {
        height += px(app, items && !items[i].name ? MENU_GAP : MENU_ROW);
    }
    return height;
}

static lv_obj_t *menu_list(VerseApp *app, lv_obj_t *cover, int x, int row_y,
                           int width, int height, int max_height)
{
    int shown = LV_MIN(height, max_height);
    lv_obj_t *box = menu_box(cover, x, flyout_y(app, row_y, shown), width,
                             shown, &app->theme);
    if (shown < height) {
        lv_obj_set_scrollable(box, true);
        lv_obj_set_scroll_elastic(box, false);
        lv_obj_set_scroll_momentum(box, false);
        lv_obj_set_scroll_dir(box, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_pad_bottom(box, px(app, MENU_PAD), 0);
    }
    return box;
}

static bool current_table(const VerseApp *app, AetherMarkdownTableCell *cell,
                          bool *has_body)
{
    if (!app->tab) {
        return false;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    int32_t cursor = app->editor ? (int32_t)lv_textarea_get_cursor_pos(app->editor)
                                  : note->history[note->index].cursor;
    if (!verse_application_table_cell(&app->application, cursor, cell)) {
        return false;
    }
    AetherMarkdownTableCell body;
    *has_body = cell->row > 1 || verse_application_table_cell_at(
        &app->application, cursor, 1, 0, &body);
    return true;
}

static bool table_available(const VerseApp *app, Command action,
                            const AetherMarkdownTableCell *cell, bool has_body)
{
    if (!cell) {
        return false;
    }
    if (action == TABLE_SELECT_CELL) {
        return cell->row != 1;
    }
    if (app->read_only) {
        return false;
    }
    switch (action) {
        case TABLE_COLUMN_LEFT: return cell->column > 0;
        case TABLE_COLUMN_RIGHT: return cell->column + 1 < cell->columns;
        case TABLE_DELETE_COLUMN: return cell->columns > 1;
        case TABLE_ROW_ABOVE: case TABLE_ROW_BELOW: return cell->row != 1;
        case TABLE_DELETE_ROW: return cell->row != 1 && has_body;
        case TABLE_TRANSPOSE: return cell->columns > 1 || has_body;
        default: return true;
    }
}

static void dismiss_submenu(VerseApp *app)
{
    if (app->submenu) {
        lv_obj_delete(app->submenu);
        activate(app->submenu_row, &app->theme, false);
        app->submenu = app->submenu_row = NULL;
    }
}

static void close_submenu(lv_event_t *event)
{
    dismiss_submenu(lv_event_get_user_data(event));
}

static const MenuItem *submenu_catalog(Command kind, int *count)
{
    switch (kind) {
        case EXPORT_FILE: *count = ITEM_COUNT(export_items); return export_items;
        case COPY_AS: *count = ITEM_COUNT(copy_items); return copy_items;
        case SELECT_MENU: *count = ITEM_COUNT(selection_items); return selection_items;
        case DELETE_SELECTION: *count = ITEM_COUNT(delete_items); return delete_items;
        case LINE_ENDING: *count = ITEM_COUNT(line_ending_items); return line_ending_items;
        case TABLE_MENU: *count = ITEM_COUNT(table_items); return table_items;
        default: *count = 0; return NULL;
    }
}

static MenuItem recent_item(const VerseApp *app, int index, char *label,
                             int capacity)
{
    if (!app->recent_count) {
        return (MenuItem){UNAVAILABLE, "无最近文件", NULL};
    }
    const wchar_t *path = app->recent[index];
    const wchar_t *slash = wcsrchr(path, L'\\');
    const wchar_t *name = slash ? slash + 1 : path;
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, name,
                             -1, label, capacity, NULL, NULL)) {
        return (MenuItem){UNAVAILABLE, "文件名无法显示", NULL};
    }
    return (MenuItem){(Command)(RECENT_ID + index), label, NULL};
}

static void fill_submenu(VerseApp *app, Command kind, const MenuItem *items,
                         int count, int width)
{
    AetherMarkdownTableCell cell;
    bool has_body = false;
    bool table = kind == TABLE_MENU;
    bool in_table = table && current_table(app, &cell, &has_body);
    int y = px(app, MENU_PAD);
    for (int i = 0; i < count; ++i) {
        char label[AETHER_MARKDOWN_PATH * 4];
        MenuItem item = items ? items[i] : kind == RECENT_MENU ?
            recent_item(app, i, label, sizeof(label)) :
            (MenuItem){(Command)(CODE_ID + i), verse_code_name(i), NULL};
        if (!item.name) {
            separator(app->submenu, width, y, &app->theme);
            y += px(app, MENU_GAP);
            continue;
        }
        bool enabled = table ? table_available(app, item.action,
            in_table ? &cell : NULL, has_body) : available(app, item.action);
        menu_row(app, app->submenu, &item, width, y, kind == NONE && i == app->code,
                 enabled);
        y += px(app, MENU_ROW);
    }
    if (kind == RECENT_MENU) {
        lv_obj_add_event_cb(app->submenu, close_submenu, LV_EVENT_HOVER_LEAVE, app);
        const MenuItem clear = {CLEAR_RECENT, "清除最近文件", NULL};
        separator(app->submenu, width, y, &app->theme);
        lv_obj_t *entry = menu_item(app, app->submenu, &clear, width,
                                    y + px(app, MENU_GAP), false);
        lv_obj_add_event_cb(entry, close_submenu, LV_EVENT_HOVER_OVER, app);
    }
}

static void open_submenu(lv_event_t *event)
{
    lv_obj_t *row = lv_event_get_current_target(event);
    lv_obj_t *parent = lv_obj_get_parent(row);
    lv_obj_t *cover = lv_obj_get_parent(parent);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(cover));
    if (app->submenu_row == row) {
        return;
    }
    dismiss_submenu(app);
    Command kind = (Command)(uintptr_t)lv_event_get_user_data(event);
    int count;
    const MenuItem *items = submenu_catalog(kind, &count);
    if (kind == RECENT_MENU) {
        count = LV_MAX(1, app->recent_count);
    } else if (kind == NONE) {
        count = VERSE_CODE_COUNT;
    }
    int width = px(app, MENU_WIDTH);
    int height = list_height(app, items, count);
    if (kind == RECENT_MENU) {
        height += px(app, MENU_GAP) + px(app, MENU_ROW);
    }
    lv_obj_update_layout(cover);
    lv_area_t bounds, anchor;
    lv_obj_get_coords(parent, &bounds);
    lv_obj_get_coords(row, &anchor);
    int x = bounds.x2 + 1 - px(app, MENU_OVERLAP);
    if (x + width > app->width - 8) {
        x = LV_MAX(8, bounds.x1 - width + px(app, MENU_OVERLAP));
    }
    app->submenu = menu_list(app, cover, x, anchor.y1, width, height,
                             app->height - 16);
    app->submenu_row = row;
    fill_submenu(app, kind, items, count, width);
    activate(row, &app->theme, true);
}

static void theme_menu(VerseApp *app, lv_obj_t *cover, int x, int row_y)
{
    int width = px(app, MENU_WIDTH);
    int step = px(app, MENU_ROW);
    int gap = px(app, MENU_GAP);
    int padding = px(app, MENU_PAD);
    int height = (VERSE_UI_COUNT + 1) * step + 2 * (gap + padding) + 2;
    lv_obj_t *box = menu_box(cover, x, flyout_y(app, row_y, height),
                             width, height, &app->theme);
    app->flyout = box;
    int y = padding;
    for (int i = 0; i < VERSE_UI_COUNT; ++i) {
        if (i == 7) {
            separator(box, width, y, &app->theme);
            y += gap;
        }
        MenuItem item = {(Command)(UI_ID + i), verse_ui_name(i), NULL};
        lv_obj_t *row = menu_item(app, box, &item, width, y, i == app->ui);
        lv_obj_add_event_cb(row, close_submenu, LV_EVENT_HOVER_OVER, app);
        y += step;
    }
    separator(box, width, y, &app->theme);
    MenuItem item = {NONE, "代码主题", "›"};
    lv_obj_t *row = menu_item(app, box, &item, width, y + gap, false);
    lv_obj_add_event_cb(row, open_submenu, LV_EVENT_HOVER_OVER, NULL);
    lv_obj_add_event_cb(row, open_submenu, LV_EVENT_CLICKED, NULL);
}

static void open_category(lv_event_t *event)
{
    lv_obj_t *row = lv_event_get_current_target(event);
    lv_obj_t *root = lv_obj_get_parent(row);
    lv_obj_t *cover = lv_obj_get_parent(root);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(cover));
    if (app->menu_row == row) {
        return;
    }
    dismiss_submenu(app);
    if (app->flyout) {
        lv_obj_delete(app->flyout);
        activate(app->menu_row, &app->theme, false);
    }
    app->menu_row = row;
    activate(row, &app->theme, true);
    MenuCategory category = (MenuCategory)(uintptr_t)lv_event_get_user_data(event);
    int step = px(app, MENU_ROW);
    int gap = px(app, MENU_GAP);
    int padding = px(app, MENU_PAD);
    int row_y = px(app, MENU_TOP) + padding + (int)category * step;
    int x = px(app, 10 + MENU_WIDTH - MENU_OVERLAP);
    if (category == THEME_MENU) {
        theme_menu(app, cover, x, row_y);
        return;
    }
    const MenuItem *items = categories[category].items;
    int count = categories[category].count;
    int width = px(app, category == FILE_MENU ? 252 :
                        category == VIEW_MENU ? 260 : MENU_WIDTH);
    int height = list_height(app, items, count);
    lv_obj_t *box = menu_list(app, cover, x, row_y, width, height,
                              app->height - px(app, MENU_TOP) - 8);
    app->flyout = box;
    int y = padding;
    for (int i = 0; i < count; ++i) {
        if (items[i].name) {
            Command action = items[i].action;
            bool checked = (action == TOGGLE_SIDE && app->sidebar) ||
                (action == STATUS_FOCUS && app->focus_mode) ||
                (action == VIEW_TOOLBAR && app->toolbar) ||
                (action == VIEW_STATUSBAR && app->statusbar) ||
                (action == VIEW_READ_ONLY && app->read_only) ||
                (action == VIEW_FULLSCREEN && app->fullscreen) ||
                (app->tab && ((action == TOGGLE_SOURCE &&
                 app->tab->mode == SOURCE_MODE) || (action == TOGGLE_SPLIT &&
                 app->tab->mode == SPLIT_MODE)));
            MenuItem item = items[i];
            if (action == RECENT_MENU || action == EXPORT_FILE ||
                action == TABLE_MENU) {
                item.action = NONE;
            }
            lv_obj_t *entry = menu_item(app, box, &item, width, y, checked);
            if (action == RECENT_MENU || action == EXPORT_FILE ||
                action == COPY_AS || action == SELECT_MENU || action == TABLE_MENU ||
                action == DELETE_SELECTION || action == LINE_ENDING) {
                void *kind = (void *)(uintptr_t)action;
                lv_obj_add_event_cb(entry, open_submenu, LV_EVENT_HOVER_OVER, kind);
                lv_obj_add_event_cb(entry, open_submenu, LV_EVENT_CLICKED, kind);
            } else if (category == FILE_MENU || category == PARAGRAPH_MENU) {
                lv_obj_add_event_cb(entry, close_submenu, LV_EVENT_HOVER_OVER, app);
            }
            y += step;
        } else {
            separator(box, width, y, &app->theme);
            y += gap;
        }
    }
}

bool menu_wheel(VerseApp *app, int x, int y, int delta)
{
    if (!app->menu) {
        return false;
    }
    lv_obj_t *boxes[] = {app->submenu, app->flyout};
    for (int i = 0; i < ITEM_COUNT(boxes); ++i) {
        lv_obj_t *box = boxes[i];
        if (!box) {
            continue;
        }
        lv_area_t bounds;
        lv_obj_get_coords(box, &bounds);
        if (x >= bounds.x1 && x <= bounds.x2 &&
            y >= bounds.y1 && y <= bounds.y2) {
            if (lv_obj_is_scrollable(box)) {
                if (box == app->flyout) {
                    dismiss_submenu(app);
                }
                lv_obj_scroll_by_bounded(box, 0, delta / 2, LV_ANIM_OFF);
            }
            break;
        }
    }
    return true;
}

Command menu_shortcut(WPARAM key, bool shift)
{
    switch (key) {
        case 'O': return shift ? QUICK_OPEN : OPEN_FILE;
        case 'N': return shift ? NEW_WINDOW : NEW_NOTE;
        case 'S': return shift ? SAVE_AS : SAVE_FILE;
        case 'T': return shift ? REOPEN_CLOSED : NONE;
        case 'W': return CLOSE_TAB;
        case 'Z': return UNDO;
        case 'Y': return REDO;
        case 'X': return CUT;
        case 'C': return COPY;
        case 'V': return PASTE;
        case 'A': return SELECT_ALL;
        case 'B': return BOLD;
        case 'I': return ITALIC;
        case 'U': return UNDERLINE;
        case 'M': return FORMULA_INLINE;
        case 'K': return LINK;
        case 'P': return PRINT_FILE;
        case 'F': return FIND;
        case 'D': return DELETE_SELECTION;
        case 'L': return LINE_ENDING;
        case '1': return HEADING_1;
        case '2': return HEADING_2;
        case '3': return HEADING_3;
        case '4': return HEADING_4;
        case '5': return HEADING_5;
        case '6': return HEADING_6;
        case '0': return PARAGRAPH;
        case ']': return INDENT;
        case '[': return OUTDENT;
        case ',': return PREFERENCES;
        case 'J': return STATUS_FOCUS;
        case VK_TAB: return NEXT_TAB;
        default: return NONE;
    }
}

void show_menu(VerseApp *app)
{
    /* Leave room for the longest list and both panes in a compact window. */
    int height_dpi = (app->height - 26) * 96 / (CODE_HEIGHT + 4);
    int width_dpi = (app->width - 16) * 96 / (MENU_WIDTH + 264);
    app->menu_dpi = LV_CLAMP(96, (int)GetDpiForWindow(app->window),
                             LV_MIN(height_dpi, width_dpi));
    int width = px(app, MENU_WIDTH);
    int padding = px(app, MENU_PAD);
    int step = px(app, MENU_ROW);
    int top = px(app, MENU_TOP);
    lv_obj_t *cover = shell_button(app->screen, DISMISS, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(cover, LV_OPA_TRANSP, LV_STATE_HOVERED);
    lv_obj_set_style_bg_opa(cover, LV_OPA_TRANSP, LV_STATE_PRESSED);
    lv_obj_set_style_radius(cover, 0, 0);
    if (app->menu == COLORS) {
        theme_menu(app, cover, app->width - width - 105, top + padding);
        return;
    }
    int count = (int)(sizeof(categories) / sizeof(categories[0]));
    lv_obj_t *box = menu_box(cover, px(app, 10), top, width,
                             count * step + 2 * padding + 2, &app->theme);
    for (int i = 0; i < count; ++i) {
        const MenuItem item = {NONE, categories[i].name, "›"};
        lv_obj_t *row = menu_item(app, box, &item, width,
                                   padding + i * step, false);
        void *category = (void *)(uintptr_t)i;
        lv_obj_add_event_cb(row, open_category, LV_EVENT_HOVER_OVER, category);
        lv_obj_add_event_cb(row, open_category, LV_EVENT_CLICKED, category);
    }
}
