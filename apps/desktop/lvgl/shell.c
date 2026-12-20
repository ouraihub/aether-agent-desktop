#include "shell.h"
#include "icons.h"
#include <wchar.h>
#include <lvgl/font/lv_tiny_ttf.h>

lv_obj_t *shell_panel(lv_obj_t *parent, int32_t width, int32_t height)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_size(obj, width, height);
    return obj;
}

void shell_fill(lv_obj_t *obj, uint32_t color, int radius)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
}

void shell_lift(lv_obj_t *obj, const VerseTheme *theme, int width)
{
    lv_obj_set_style_border_color(obj, lv_color_hex(theme->line), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_shadow_width(obj, width, 0);
    lv_obj_set_style_shadow_offset_y(obj, 3, 0);
    lv_obj_set_style_shadow_color(obj, lv_color_hex(0x16242a), 0);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_10, 0);
}

lv_obj_t *shell_label(lv_obj_t *parent, const char *text,
                      const lv_font_t *font, uint32_t color)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_set_event_bubble(obj, true);
    lv_label_set_text(obj, text);
    lv_obj_center(obj);
    return obj;
}

static void tooltip_clear(VerseApp *app)
{
    if (app->tooltip) {
        lv_obj_delete(app->tooltip);
        app->tooltip = NULL;
    }
    app->tooltip_owner = NULL;
}

static void tooltip_leave(lv_event_t *event)
{
    lv_obj_t *obj = lv_event_get_current_target(event);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(obj));
    if (app->tooltip_owner == obj) {
        tooltip_clear(app);
    }
}

static void tooltip_enter(lv_event_t *event)
{
    lv_obj_t *obj = lv_event_get_current_target(event);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(obj));
    const char *text = lv_event_get_user_data(event);
    lv_area_t bounds;
    lv_point_t text_size;
    const lv_font_t *font = app->store.fonts.ui;
    lv_text_get_size(&text_size, text, font, 0, 0, LV_COORD_MAX,
                     LV_TEXT_FLAG_NONE);
    int32_t width = LV_CLAMP(42, text_size.x + 20, 180);
    tooltip_clear(app);
    app->tooltip_owner = obj;
    lv_obj_get_coords(obj, &bounds);
    app->tooltip = shell_panel(app->screen, width, 26);
    lv_obj_set_clickable(app->tooltip, false);
    shell_fill(app->tooltip, app->theme.raised, 8);
    shell_lift(app->tooltip, &app->theme, 10);
    lv_obj_set_pos(app->tooltip,
                   LV_CLAMP(4, (bounds.x1 + bounds.x2 - width) / 2,
                            app->width - width - 4),
                   bounds.y1 >= 32 ? bounds.y1 - 30 : bounds.y2 + 5);
    lv_obj_move_foreground(app->tooltip);
    lv_obj_t *label = shell_label(app->tooltip, text, app->store.fonts.ui,
                                  app->theme.ink);
    lv_obj_set_width(label, width - 12);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
}

void shell_tooltip(lv_obj_t *obj, const char *text)
{
    if (!obj || !text || !text[0]) {
        return;
    }
    lv_obj_add_event_cb(obj, tooltip_enter, LV_EVENT_HOVER_OVER,
                        (void *)text);
    lv_obj_add_event_cb(obj, tooltip_leave, LV_EVENT_HOVER_LEAVE, NULL);
}



static void click(lv_event_t *event)
{
    lv_obj_t *obj = lv_event_get_current_target(event);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(obj));
    queue_command(app, (Command)(uintptr_t)lv_event_get_user_data(event));
}

lv_obj_t *shell_button(lv_obj_t *parent, Command action, int width, int height)
{
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(parent));
    lv_obj_t *obj = shell_panel(parent, width, height);
    lv_obj_set_clickable(obj, true);
    lv_obj_set_style_radius(obj, 6, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(app->theme.accent), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_20, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(obj, lv_color_hex(app->theme.ink), LV_STATE_HOVERED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_10, LV_STATE_HOVERED);
    if (action != NONE) {
        lv_obj_add_event_cb(obj, click, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)action);
    }
    return obj;
}

static void glyph(lv_obj_t *obj, const char *symbol, uint32_t color)
{
    shell_label(obj, symbol, &lv_font_montserrat_16, color);
}

void update_status(VerseApp *app)
{
    if (!app->tab || !app->status || !app->stats) {
        return;
    }
    AetherMarkdownDocument *note = app->tab->note;
    bool dirty = aether_markdown_document_dirty(note);
    uint32_t words = aether_markdown_document_word_count(aether_markdown_document_text(note));
    uint32_t minutes = words ? (words + 199) / 200 : 0;
    lv_label_set_text(app->status, dirty ? "◆  已编辑" :
                      note->path[0] ? "已保存" : "未保存");
    lv_label_set_text_fmt(app->stats, "%u 词  约 %u 分钟读完",
                          (unsigned)words, (unsigned)minutes);
    if (app->encoding_status) {
        lv_label_set_text(app->encoding_status,
            aether_markdown_encoding_name(note->encoding));
    }
}

static void top_icon(lv_obj_t *button, const char *name, uint32_t color,
                     uint32_t size)
{
    lv_obj_t *icon = verse_icon(button, name, color);
    if (icon) {
        lv_image_set_scale(icon, (size * LV_SCALE_NONE + 10) / 20);
    }
}

static const char *top_tooltip(Command action)
{
    switch (action) {
        case MENU: return "主菜单";
        case OPEN_DIR: return "文件";
        case FIND: return "搜索";
        case OPEN_WINDOW: return "反向链接";
        case TOGGLE_SIDE: return "显示/隐藏侧边栏";
        case NEW_NOTE: return "新建文档";
        case TOGGLE_SOURCE: return "源代码模式";
        case TOGGLE_SPLIT: return "分栏预览";
        case COLORS: return "更多";
        default: return "工具";
    }
}

static void top_action(VerseApp *app, lv_obj_t *bar, Command action,
                       const char *icon, int x, bool active, bool enabled)
{
    lv_obj_t *button = shell_button(bar, action, 30, 30);
    lv_obj_set_pos(button, x, 8);
    lv_obj_set_disabled(button, !enabled);
    shell_tooltip(button, top_tooltip(action));
    if (active) {
        shell_fill(button, app->theme.accent_soft, 7);
        lv_obj_set_style_border_width(button, 1, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(app->theme.accent), 0);
        lv_obj_set_style_border_opa(button, LV_OPA_30, 0);
        lv_obj_set_style_border_post(button, true, 0);
    }
    uint32_t color = !enabled ? app->theme.muted :
                     active ? app->theme.accent : app->theme.soft;
    top_icon(button, icon, color, 16);
}

static void top_bar(VerseApp *app)
{
    VerseTheme *t = &app->theme;
    lv_obj_t *bar = shell_panel(app->screen, LV_PCT(100), 46);
    bool sidebar_visible = app->sidebar && !app->focus_mode;
    top_action(app, bar, MENU, "menu", 9, app->menu == MENU, true);
    top_action(app, bar, OPEN_DIR, "folder-tree", 94, sidebar_visible, true);
    top_action(app, bar, UNAVAILABLE, "outline", 126, false, false);
    top_action(app, bar, FIND, "search", 158, false, app->tab != NULL);
    top_action(app, bar, OPEN_WINDOW, "link-horizontal", 190, false, true);
    top_action(app, bar, TOGGLE_SIDE, sidebar_visible ? "panel-close" : "panel-open",
               238, false, true);
    top_action(app, bar, NEW_NOTE, "plus", 278, false, true);

    int x = 316;
    lv_obj_t *tabs = shell_panel(bar, lv_pct(100), 46);
    lv_obj_set_width(tabs, lv_obj_get_width(app->screen) - x - 230);
    lv_obj_set_x(tabs, x);
    lv_obj_set_scrollable(tabs, true);
    lv_obj_set_scroll_dir(tabs, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(tabs, LV_SCROLLBAR_MODE_OFF);
    lv_obj_t *active = NULL;
    for (int i = 0; i < app->count; ++i) {
        Tab *tab = &app->tabs[i];
        lv_obj_t *item = shell_button(tabs, (Command)(TAB_ID + i), 116, 32);
        lv_obj_set_pos(item, i * 119, 7);
        lv_obj_t *title = shell_label(item, tab->title, app->store.fonts.ui, t->ink);
        lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(title, 83);
        lv_obj_align(title, LV_ALIGN_LEFT_MID, 10, 0);
        if (tab == app->tab) {
            active = item;
            shell_fill(item, t->paper, 9);
            shell_lift(item, t, 6);
            lv_obj_t *mark = shell_panel(item, 14, 2);
            shell_fill(mark, t->accent, 1);
            lv_obj_align(mark, LV_ALIGN_BOTTOM_MID, 0, -2);
            lv_obj_t *close = shell_button(item, CLOSE_TAB, 23, 23);
            lv_obj_align(close, LV_ALIGN_RIGHT_MID, -2, 0);
            app->marker = shell_label(close, "×", app->store.fonts.ui, t->muted);
        } else if (aether_markdown_document_dirty(tab->note)) {
            lv_obj_t *dot = shell_panel(item, 6, 6);
            shell_fill(dot, t->seal, 3);
            lv_obj_align(dot, LV_ALIGN_RIGHT_MID, -9, 0);
        }
    }
    lv_obj_t *plus = shell_button(tabs, NEW_NOTE, 30, 30);
    lv_obj_set_pos(plus, app->count * 119 + 2, 8);
    top_icon(plus, "plus", t->soft, 16);
    if (active) {
        lv_obj_scroll_to_view(active, LV_ANIM_OFF);
    }

    top_action(app, bar, TOGGLE_SOURCE, "code-source", app->width - 222,
               app->tab && app->tab->mode == SOURCE_MODE, app->tab != NULL);
    top_action(app, bar, TOGGLE_SPLIT, "columns", app->width - 190,
               app->tab && app->tab->mode == SPLIT_MODE, app->tab != NULL);
    top_action(app, bar, COLORS, "ellipsis", app->width - 158,
               app->menu == COLORS, true);
    lv_obj_t *minimize = shell_button(bar, WINDOW_MINIMIZE, 42, 46);
    lv_obj_align(minimize, LV_ALIGN_RIGHT_MID, -92, 0);
    top_icon(minimize, "window-minimize", t->soft, 14);
    lv_obj_t *maximize = shell_button(bar, WINDOW_MAXIMIZE, 42, 46);
    lv_obj_align(maximize, LV_ALIGN_RIGHT_MID, -46, 0);
    top_icon(maximize, IsZoomed(app->window) ? "window-restore" : "window-maximize",
             t->soft, 14);
    lv_obj_t *close = shell_button(bar, WINDOW_CLOSE, 46, 46);
    lv_obj_align(close, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_radius(close, 0, 0);
    top_icon(close, "window-close", t->soft, 14);
}

static void sidebar(VerseApp *app)
{
    VerseTheme *t = &app->theme;
    lv_obj_t *side = shell_panel(app->screen, 264, lv_pct(91));
    app->side = side;
    lv_obj_set_pos(side, 0, 46);
    lv_obj_set_scrollable(side, true);
    lv_obj_set_scroll_dir(side, LV_DIR_VER);
    static const char *const side_icons[] = {
        "file-plus", "folder-plus", "list", "sort-asc"
    };
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *tool = shell_button(side, UNAVAILABLE, 28, 28);
        lv_obj_set_pos(tool, 136 + i * 31, 7);
        lv_obj_set_disabled(tool, true);
        (void)verse_icon(tool, side_icons[i], t->muted);
    }
    lv_obj_t *caption = shell_label(side, !app->folder.path[0] ? "尚未打开文件夹。" :
        app->folder.count ? "Markdown 文件" : "未找到 Markdown 文件。",
        app->store.fonts.caption, t->muted);
    lv_obj_set_pos(caption, 16, 24);
    lv_obj_set_align(caption, LV_ALIGN_TOP_LEFT);
    lv_obj_t *open = shell_button(side, OPEN_DIR, 91, 30);
    lv_obj_set_pos(open, 16, 52);
    shell_fill(open, t->accent, 7);
    shell_lift(open, t, 10);
    lv_obj_set_style_border_width(open, 0, 0);
    shell_label(open, "打开文件夹", app->store.fonts.ui, t->accent_ink);
    for (int i = 0; i < app->folder.count; ++i) {
        char name[AETHER_MARKDOWN_PATH * 4];
        if (WideCharToMultiByte(CP_UTF8, 0, app->folder.files[i], -1, name,
                                sizeof(name), NULL, NULL)) {
            lv_obj_t *file = shell_button(side, (Command)(FILE_ID + i), 235, 30);
            lv_obj_set_pos(file, 14, 98 + 31 * i);
            lv_obj_t *text = shell_label(file, name, app->store.fonts.ui, t->soft);
            lv_obj_set_width(text, 210);
            lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_DOTS);
        }
    }
    int recent_y = 108 + 31 * app->folder.count;
    lv_obj_t *recent = shell_label(side, "最近使用", app->store.fonts.caption,
                                   t->muted);
    lv_obj_set_pos(recent, 16, recent_y);
    lv_obj_set_align(recent, LV_ALIGN_TOP_LEFT);
    for (int i = 0; i < app->recent_count; ++i) {
        const wchar_t *leaf = wcsrchr(app->recent[i], L'\\');
        char name[AETHER_MARKDOWN_PATH * 4];
        if (leaf && WideCharToMultiByte(CP_UTF8, 0, leaf + 1, -1, name,
                                       sizeof(name), NULL, NULL)) {
            lv_obj_t *file = shell_button(side, (Command)(RECENT_ID + i),
                                          235, 30);
            lv_obj_set_pos(file, 14, recent_y + 25 + 31 * i);
            lv_obj_t *text = shell_label(file, name, app->store.fonts.ui,
                                         t->soft);
            lv_obj_set_width(text, 210);
            lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_DOTS);
        }
    }
}

static void welcome(VerseApp *app)
{
    VerseTheme *t = &app->theme;
    lv_obj_update_layout(app->paper);
    int32_t width = lv_obj_get_width(app->paper);
    int32_t height = lv_obj_get_height(app->paper);
    int32_t card_width = LV_MIN(830, width - 80);
    int32_t card_height = LV_MIN(696, height - 40);
    int32_t list_width = LV_MIN(600, card_width - 96);
    lv_obj_t *card = shell_panel(app->paper, card_width, card_height);
    lv_obj_set_pos(card, (width - card_width) / 2,
                   (height - card_height) / 2);
    if (width >= 880) {
        lv_obj_t *motto = shell_label(app->paper, "所\n写\n，\n即\n所\n见\n。",
                                      app->store.fonts.bold, t->soft);
        lv_obj_set_width(motto, 42);
        lv_obj_set_style_text_align(motto, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(motto, 9, 0);
        lv_obj_set_pos(motto, width - 78, 44);
        lv_obj_t *stamp = shell_panel(app->paper, 10, 10);
        shell_fill(stamp, t->seal, 2);
        lv_obj_set_pos(stamp, width - 62, 268);
    }
    lv_obj_t *emblem = shell_panel(card, 132, 132);
    lv_obj_set_pos(emblem, (card_width - 132) / 2, 72);
    lv_obj_set_style_border_color(emblem, lv_color_hex(t->ink), 0);
    lv_obj_set_style_border_width(emblem, 4, 0);
    lv_obj_set_style_radius(emblem, 66, 0);
    lv_obj_t *nib = shell_label(emblem, "V", app->store.brand, t->ink);
    lv_obj_set_y(nib, 8);
    lv_obj_t *seal = shell_panel(emblem, 12, 12);
    shell_fill(seal, t->seal, 2);
    lv_obj_align(seal, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_t *name = shell_label(card, "Verse", app->store.brand, t->ink);
    lv_obj_set_pos(name, (card_width - 180) / 2, 226);
    lv_obj_t *sub = shell_label(card, "用 Markdown 书写，所见即成文。",
                          app->store.fonts.body, t->soft);
    lv_obj_set_pos(sub, (card_width - 360) / 2, 298);
    lv_obj_t *list = shell_panel(card, list_width, 194);
    lv_obj_set_pos(list, (card_width - list_width) / 2, 358);
    shell_fill(list, t->raised, 14);
    shell_lift(list, t, 16);
    static const Command actions[] = {NEW_NOTE, OPEN_FILE, SAMPLE, MEETING};
    static const char *const names[] = {
        "新建文档", "打开文档", "阅读示例 · 雨后手记", "新建会议纪要"};
    static const char *const icons[] = {
        LV_SYMBOL_PLUS, LV_SYMBOL_DIRECTORY, LV_SYMBOL_FILE, LV_SYMBOL_LIST};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *row = shell_button(list, actions[i], lv_pct(96), 43);
        lv_obj_set_pos(row, 7, 7 + 45 * i);
        lv_obj_t *icon = shell_panel(row, 28, 28);
        lv_obj_set_clickable(icon, false);
        lv_obj_align(icon, LV_ALIGN_LEFT_MID, 8, 0);
        shell_fill(icon, t->accent_soft, 7);
        glyph(icon, icons[i], t->accent);
        lv_obj_t *text = shell_label(row, names[i], app->store.fonts.ui, t->ink);
        lv_obj_align(text, LV_ALIGN_LEFT_MID, 48, 0);
        if (i < 2) {
            lv_obj_t *key = shell_label(row, i ? "Ctrl+O" : "Ctrl+N",
                                  app->store.fonts.caption, t->muted);
            lv_obj_align(key, LV_ALIGN_RIGHT_MID, -12, 0);
        }
    }
}

void show_shell(VerseApp *app)
{
    lv_obj_t *screen = app->screen;
    paper_blink_stop(app);
    lv_obj_clean(screen);
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_user_data(screen, app);
    app->editor = app->document = app->paper = app->side = NULL;
    app->tooltip = NULL;
    app->format = app->editor_tools = app->paragraph_popup = NULL;
    app->find_bar = app->find_input = NULL;
    app->dialog_overlay = NULL;
    app->link_dialog = app->link_address = app->link_text = app->link_title = NULL;
    app->formula_input = app->formula_preview = NULL;
    app->table_toolbar = NULL;
    app->status = app->stats = app->encoding_status = NULL;
    app->menu_row = app->flyout = app->submenu = app->submenu_row = NULL;
    app->dragging = false;
    app->goal_x = -1;
    app->surrogate = 0;
    app->preview = false;
    VerseTheme *t = &app->theme;
    shell_fill(screen, t->chrome, 0);
    lv_obj_set_style_bg_color(screen,
        lv_color_mix(lv_color_hex(t->accent), lv_color_hex(t->chrome), 15), 0);
    lv_obj_set_style_bg_grad_color(screen, lv_color_hex(t->chrome), 0);
    lv_obj_set_style_bg_grad_stop(screen, 100, 0);
    lv_obj_set_style_bg_grad_dir(screen, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_bg_main_stop(screen, 0, 0);
    int side = app->sidebar && !app->focus_mode ? 264 : 0;
    top_bar(app);
    if (side) {
        sidebar(app);
    }
    lv_obj_t *frame = shell_panel(screen, lv_obj_get_width(screen) - side - 8,
                            lv_obj_get_height(screen) - 54);
    lv_obj_set_pos(frame, side, 46);
    shell_fill(frame, t->paper, 12);
    shell_lift(frame, t, 22);
    lv_obj_set_style_clip_corner(frame, true, 0);
    if (app->tab && app->statusbar) {
        lv_obj_t *foot = shell_panel(frame, lv_pct(100), 28);
        lv_obj_align(foot, LV_ALIGN_BOTTOM_LEFT, 0, 0);
        lv_obj_set_style_border_width(foot, 1, 0);
        lv_obj_set_style_border_side(foot, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(foot, lv_color_hex(t->line), 0);
        app->status = shell_label(foot, "", app->store.fonts.caption, t->muted);
        lv_obj_set_width(app->status, 150);
        lv_obj_align(app->status, LV_ALIGN_LEFT_MID, 14, 0);
        app->stats = shell_label(foot, "", app->store.fonts.caption, t->muted);
        lv_obj_align(app->stats, LV_ALIGN_RIGHT_MID, -228, 0);
        lv_obj_t *format = shell_label(foot, app->tab->note->crlf ? "CRLF" : "LF",
                                 app->store.fonts.caption, t->muted);
        lv_obj_align(format, LV_ALIGN_RIGHT_MID, -174, 0);
        app->encoding_status = shell_label(foot,
            aether_markdown_encoding_name(app->tab->note->encoding),
            app->store.fonts.caption, t->muted);
        lv_obj_align(app->encoding_status, LV_ALIGN_RIGHT_MID, -118, 0);
        lv_obj_t *divider = shell_panel(foot, 1, 16);
        shell_fill(divider, t->line, 0);
        lv_obj_align(divider, LV_ALIGN_RIGHT_MID, -92, 0);
        lv_obj_t *focus = shell_button(foot, STATUS_FOCUS, 28, 26);
        lv_obj_align(focus, LV_ALIGN_RIGHT_MID, -58, 0);
        glyph(focus, LV_SYMBOL_GPS, t->muted);
        if (app->focus_mode) {
            shell_fill(focus, t->accent_soft, 6);
        }
        lv_obj_t *keyboard = shell_button(foot, STATUS_KEYBOARD, 28, 26);
        lv_obj_align(keyboard, LV_ALIGN_RIGHT_MID, -18, 0);
        glyph(keyboard, LV_SYMBOL_KEYBOARD, t->muted);
    }
    if (app->tab) {
        lv_obj_t *body = shell_panel(frame, lv_pct(100),
            app->height - 54 - (app->statusbar ? 30 : 2));
        document_page(app, body);
    } else {
        app->paper = frame;
        welcome(app);
    }
    if (app->menu) {
        show_menu(app);
    }
    lv_obj_invalidate(screen);
}
