#include "shell.h"
#include <stdio.h>
#include <wchar.h>

static lv_obj_t *panel(lv_obj_t *parent, int32_t width, int32_t height)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_size(obj, width, height);
    return obj;
}

static void fill(lv_obj_t *obj, uint32_t color, int radius)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
}

static void lift(lv_obj_t *obj, const VerseTheme *theme, int width)
{
    lv_obj_set_style_border_color(obj, lv_color_hex(theme->line), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_shadow_width(obj, width, 0);
    lv_obj_set_style_shadow_offset_y(obj, 3, 0);
    lv_obj_set_style_shadow_color(obj, lv_color_hex(0x16242a), 0);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_10, 0);
}

static lv_obj_t *label(lv_obj_t *parent, const char *text,
                       const lv_font_t *font, uint32_t color)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_label_set_text(obj, text);
    lv_obj_center(obj);
    return obj;
}

static void click(lv_event_t *event)
{
    lv_obj_t *obj = lv_event_get_current_target(event);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(obj));
    queue_command(app, (Command)(uintptr_t)lv_event_get_user_data(event));
}

static lv_obj_t *button(lv_obj_t *parent, Command action, int width, int height)
{
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(parent));
    lv_obj_t *obj = panel(parent, width, height);
    lv_obj_set_clickable(obj, true);
    lv_obj_set_style_radius(obj, 6, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(app->theme.accent), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_20, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(obj, lv_color_hex(app->theme.ink), LV_STATE_HOVERED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_10, LV_STATE_HOVERED);
    lv_obj_add_event_cb(obj, click, LV_EVENT_CLICKED, (void *)(uintptr_t)action);
    return obj;
}

static void glyph(lv_obj_t *obj, const char *symbol, uint32_t color)
{
    label(obj, symbol, &lv_font_montserrat_16, color);
}

static lv_obj_t *icon_line(lv_obj_t *parent,
                           const lv_point_precise_t *points,
                           uint32_t count, uint32_t color, int width)
{
    lv_obj_t *line = lv_line_create(parent);
    lv_line_set_points(line, points, count);
    lv_obj_set_style_line_color(line, lv_color_hex(color), 0);
    lv_obj_set_style_line_width(line, width, 0);
    lv_obj_set_style_line_rounded(line, true, 0);
    lv_obj_set_clickable(line, false);
    lv_obj_set_size(line, 16, 16);
    lv_obj_center(line);
    return line;
}

static void window_icon(lv_obj_t *parent, Command command, uint32_t color)
{
    static const lv_point_precise_t minimize[] = {{0, 6}, {14, 6}};
    static const lv_point_precise_t maximize[] = {
        {1, 1}, {13, 1}, {13, 13}, {1, 13}, {1, 1}};
    static const lv_point_precise_t close_a[] = {{2, 2}, {12, 12}};
    static const lv_point_precise_t close_b[] = {{12, 2}, {2, 12}};

    switch (command) {
        case WINDOW_MINIMIZE:
            icon_line(parent, minimize, 2, color, 2);
            break;
        case WINDOW_MAXIMIZE:
            icon_line(parent, maximize, 5, color, 2);
            break;
        case WINDOW_CLOSE:
            icon_line(parent, close_a, 2, color, 2);
            icon_line(parent, close_b, 2, color, 2);
            break;
        default:
            break;
    }
}

void update_status(VerseApp *app)
{
    if (!app->tab || !app->status || !app->stats) {
        return;
    }
    Note *note = &app->tab->note;
    bool dirty = note_dirty(note);
    uint32_t words = note_word_count(note_text(note));
    uint32_t minutes = words ? (words + 199) / 200 : 0;
    lv_label_set_text(app->status, dirty ? "◆  已编辑" :
                      note->path[0] ? "已保存" : "未保存");
    lv_label_set_text_fmt(app->stats, "%u 词  约 %u 分钟读完",
                          (unsigned)words, (unsigned)minutes);
}

static void top_bar(VerseApp *app, int side)
{
    VerseTheme *t = &app->theme;
    lv_obj_t *bar = panel(app->screen, LV_PCT(100), 46);
    lv_obj_t *menu = button(bar, MENU, 30, 30);
    lv_obj_set_pos(menu, 9, 8);
    glyph(menu, LV_SYMBOL_LIST, t->soft);
    lv_obj_t *toggle = button(bar, TOGGLE_SIDE, 30, 30);
    lv_obj_set_pos(toggle, side ? side - 38 : 44, 8);
    glyph(toggle, side ? LV_SYMBOL_LEFT : LV_SYMBOL_RIGHT, t->soft);
    if (side) {
        lv_obj_t *open = button(bar, OPEN_DIR, 29, 29);
        lv_obj_set_pos(open, 92, 9);
        fill(open, t->accent_soft, 7);
        glyph(open, LV_SYMBOL_DIRECTORY, t->accent);
        lv_obj_t *file = button(bar, OPEN_FILE, 29, 29);
        lv_obj_set_pos(file, 124, 9);
        glyph(file, LV_SYMBOL_FILE, t->soft);
    }
    int x = side ? side : 78;
    lv_obj_t *tabs = panel(bar, lv_pct(100), 46);
    lv_obj_set_width(tabs, lv_obj_get_width(app->screen) - x - 260);
    lv_obj_set_x(tabs, x);
    lv_obj_set_scrollable(tabs, true);
    lv_obj_set_scroll_dir(tabs, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(tabs, LV_SCROLLBAR_MODE_OFF);
    lv_obj_t *active = NULL;
    for (int i = 0; i < app->count; ++i) {
        Tab *tab = &app->tabs[i];
        lv_obj_t *item = button(tabs, (Command)(TAB_ID + i), 116, 32);
        lv_obj_set_pos(item, i * 119, 7);
        lv_obj_t *title = label(item, tab->title, app->store.fonts.ui, t->ink);
        lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(title, 83);
        lv_obj_align(title, LV_ALIGN_LEFT_MID, 10, 0);
        if (tab == app->tab) {
            active = item;
            fill(item, t->paper, 9);
            lift(item, t, 6);
            lv_obj_t *mark = panel(item, 14, 2);
            fill(mark, t->accent, 1);
            lv_obj_align(mark, LV_ALIGN_BOTTOM_MID, 0, -2);
            lv_obj_t *close = button(item, CLOSE_TAB, 23, 23);
            lv_obj_align(close, LV_ALIGN_RIGHT_MID, -2, 0);
            app->marker = label(close, "×", app->store.fonts.ui, t->muted);
        } else if (note_dirty(&tab->note)) {
            lv_obj_t *dot = panel(item, 6, 6);
            fill(dot, t->seal, 3);
            lv_obj_align(dot, LV_ALIGN_RIGHT_MID, -9, 0);
        }
    }
    lv_obj_t *plus = button(tabs, NEW_NOTE, 30, 30);
    lv_obj_set_pos(plus, app->count * 119 + 2, 8);
    label(plus, "+", app->store.fonts.body, t->soft);
    if (active) {
        lv_obj_scroll_to_view(active, LV_ANIM_OFF);
    }
    if (app->tab) {
        lv_obj_t *save = button(bar, SAVE_FILE, 30, 30);
        lv_obj_align(save, LV_ALIGN_RIGHT_MID, -202, 0);
        glyph(save, LV_SYMBOL_SAVE, t->soft);
        lv_obj_t *source = button(bar, TOGGLE_SOURCE, 31, 30);
        lv_obj_align(source, LV_ALIGN_RIGHT_MID, -170, 0);
        lv_obj_t *split = button(bar, TOGGLE_SPLIT, 31, 30);
        lv_obj_align(split, LV_ALIGN_RIGHT_MID, -138, 0);
        if (app->tab->mode != READ_MODE) {
            fill(app->tab->mode == SPLIT_MODE ? split : source, t->accent_soft, 6);
        }
        label(source, "</>", app->store.fonts.code, t->soft);
        label(split, "[|]", app->store.fonts.code, t->soft);
    }
    lv_obj_t *more = button(bar, COLORS, 31, 30);
    lv_obj_align(more, LV_ALIGN_RIGHT_MID, -138, 0);
    label(more, "···", app->store.fonts.bold, t->soft);

    lv_obj_t *minimize = button(bar, WINDOW_MINIMIZE, 42, 46);
    lv_obj_align(minimize, LV_ALIGN_RIGHT_MID, -92, 0);
    window_icon(minimize, WINDOW_MINIMIZE, t->soft);

    lv_obj_t *maximize = button(bar, WINDOW_MAXIMIZE, 42, 46);
    lv_obj_align(maximize, LV_ALIGN_RIGHT_MID, -46, 0);
    window_icon(maximize, WINDOW_MAXIMIZE, t->soft);

    lv_obj_t *close = button(bar, WINDOW_CLOSE, 46, 46);
    lv_obj_align(close, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_radius(close, 0, 0);
    window_icon(close, WINDOW_CLOSE, t->soft);
}

static void sidebar(VerseApp *app)
{
    VerseTheme *t = &app->theme;
    lv_obj_t *side = panel(app->screen, 264, lv_pct(91));
    app->side = side;
    lv_obj_set_pos(side, 0, 46);
    lv_obj_set_scrollable(side, true);
    lv_obj_set_scroll_dir(side, LV_DIR_VER);
    lv_obj_t *caption = label(side, !app->folder.path[0] ? "尚未打开文件夹。" :
        app->folder.count ? "Markdown 文件" : "未找到 Markdown 文件。",
        app->store.fonts.caption, t->muted);
    lv_obj_set_pos(caption, 16, 24);
    lv_obj_set_align(caption, LV_ALIGN_TOP_LEFT);
    lv_obj_t *open = button(side, OPEN_DIR, 91, 30);
    lv_obj_set_pos(open, 16, 52);
    fill(open, t->accent, 7);
    lift(open, t, 10);
    lv_obj_set_style_border_width(open, 0, 0);
    label(open, "打开文件夹", app->store.fonts.ui, t->accent_ink);
    for (int i = 0; i < app->folder.count; ++i) {
        char name[NOTE_PATH * 4];
        if (WideCharToMultiByte(CP_UTF8, 0, app->folder.files[i], -1, name,
                                sizeof(name), NULL, NULL)) {
            lv_obj_t *file = button(side, (Command)(FILE_ID + i), 235, 30);
            lv_obj_set_pos(file, 14, 98 + 31 * i);
            lv_obj_t *text = label(file, name, app->store.fonts.ui, t->soft);
            lv_obj_set_width(text, 210);
            lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_DOTS);
        }
    }
}

static void welcome(VerseApp *app)
{
    VerseTheme *t = &app->theme;
    lv_obj_t *card = panel(app->paper, 402, 418);
    lv_obj_set_style_max_width(card, lv_pct(95), 0);
    if (lv_obj_get_width(app->screen) >= 880) {
        lv_obj_t *motto = label(app->paper, "所\n写\n，\n即\n所\n见\n。",
                                app->store.fonts.bold, t->soft);
        lv_obj_set_style_text_line_space(motto, 9, 0);
        lv_obj_align(motto, LV_ALIGN_TOP_RIGHT, -48, 44);
        lv_obj_t *stamp = panel(app->paper, 10, 10);
        fill(stamp, t->seal, 2);
        lv_obj_align(stamp, LV_ALIGN_TOP_RIGHT, -52, 268);
    }
    lv_obj_center(card);
    lv_obj_t *emblem = panel(card, 82, 82);
    lv_obj_align(emblem, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_border_color(emblem, lv_color_hex(t->ink), 0);
    lv_obj_set_style_border_width(emblem, 3, 0);
    lv_obj_set_style_radius(emblem, 41, 0);
    lv_obj_t *nib = label(emblem, "V", app->store.brand, t->ink);
    lv_obj_set_y(nib, 4);
    lv_obj_t *seal = panel(emblem, 9, 9);
    fill(seal, t->seal, 2);
    lv_obj_align(seal, LV_ALIGN_TOP_MID, 0, 9);
    lv_obj_t *name = label(card, "Verse", app->store.brand, t->ink);
    lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 96);
    lv_obj_t *sub = label(card, "用 Markdown 书写，所见即成文。",
                          app->store.fonts.body, t->soft);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 162);
    lv_obj_t *list = panel(card, lv_pct(100), 194);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 206);
    fill(list, t->raised, 14);
    lift(list, t, 16);
    static const Command actions[] = {NEW_NOTE, OPEN_FILE, SAMPLE, MEETING};
    static const char *const names[] = {
        "新建文档", "打开文档", "阅读示例 · 雨后手记", "新建会议纪要"};
    static const char *const icons[] = {
        LV_SYMBOL_PLUS, LV_SYMBOL_DIRECTORY, LV_SYMBOL_FILE, LV_SYMBOL_LIST};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *row = button(list, actions[i], lv_pct(96), 43);
        lv_obj_set_pos(row, 7, 7 + 45 * i);
        lv_obj_t *icon = panel(row, 28, 28);
        lv_obj_set_clickable(icon, false);
        lv_obj_align(icon, LV_ALIGN_LEFT_MID, 8, 0);
        fill(icon, t->accent_soft, 7);
        glyph(icon, icons[i], t->accent);
        lv_obj_t *text = label(row, names[i], app->store.fonts.ui, t->ink);
        lv_obj_align(text, LV_ALIGN_LEFT_MID, 48, 0);
        if (i < 2) {
            lv_obj_t *key = label(row, i ? "Ctrl+O" : "Ctrl+N",
                                  app->store.fonts.caption, t->muted);
            lv_obj_align(key, LV_ALIGN_RIGHT_MID, -12, 0);
        }
    }
}

static void popup(VerseApp *app)
{
    static const Command actions[] = {NEW_NOTE, MEETING, SAMPLE, OPEN_FILE,
        OPEN_DIR, COLORS, SYNTAX, SAVE_FILE, SAVE_AS, UNDO, REDO, CLOSE_TAB};
    static const char *const names[] = {"新建文档      Ctrl+N", "会议纪要",
        "雨后手记.md", "打开文档      Ctrl+O", "打开文件夹", "界面主题",
        "代码主题", "保存             Ctrl+S", "另存为…", "撤销             Ctrl+Z",
        "重做             Ctrl+Y", "关闭标签      Ctrl+W"};
    VerseTheme *t = &app->theme;
    bool ui = app->menu == COLORS;
    bool menus = app->menu == MENU;
    int count = menus ? (app->tab ? 12 : 7) :
                ui ? VERSE_UI_COUNT : VERSE_CODE_COUNT;
    lv_obj_t *cover = button(app->screen, app->menu, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_opa(cover, LV_OPA_TRANSP, LV_STATE_HOVERED);
    lv_obj_t *box = panel(cover, 198, count * 27 + 12);
    lv_obj_align(box, menus ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT,
                 menus ? 9 : -10, 43);
    fill(box, t->raised, 11);
    lift(box, t, 20);
    for (int i = 0; i < count; ++i) {
        bool selected = !menus && i == (ui ? app->ui : app->code);
        Command action = menus ? actions[i] : (Command)((ui ? UI_ID : CODE_ID) + i);
        lv_obj_t *row = button(box, action, 186, 27);
        lv_obj_set_pos(row, 5, 5 + 27 * i);
        if (selected) {
            fill(row, t->accent, 6);
        }
        const char *name = menus ? names[i] :
                           ui ? verse_ui_name(i) : verse_code_name(i);
        lv_obj_t *text = label(row, name, app->store.fonts.ui,
                               selected ? t->accent_ink : t->ink);
        lv_obj_align(text, LV_ALIGN_LEFT_MID, 10, 0);
    }
}

static void format_bar(VerseApp *app)
{
    static const char *const items[] = {"B", "I", "S", "`", "==", "[]"};
    static const Command actions[] = {BOLD, ITALIC, STRIKE, INLINE_CODE,
                                      HIGHLIGHT, LINK};
    app->format = panel(app->screen, 202, 36);
    fill(app->format, app->theme.raised, 9);
    lift(app->format, &app->theme, 14);
    lv_obj_set_hidden(app->format, true);
    for (int i = 0; i < 6; ++i) {
        lv_obj_t *item = button(app->format, actions[i], 31, 28);
        lv_obj_set_pos(item, 4 + 32 * i, 3);
        label(item, items[i], app->store.fonts.bold, app->theme.ink);
    }
}

static void page(VerseApp *app, lv_obj_t *frame)
{
    VerseTheme *t = &app->theme;
    bool split = app->tab->mode == SPLIT_MODE;
    format_bar(app);
    if (app->tab->mode != READ_MODE) {
        lv_obj_t *editor = lv_textarea_create(frame);
        app->editor = editor;
        lv_obj_set_size(editor, lv_pct(split ? 50 : 100), lv_pct(100));
        lv_obj_set_style_radius(editor, 0, 0);
        lv_obj_set_style_pad_all(editor, 25, 0);
        lv_obj_set_style_bg_color(editor, lv_color_hex(t->paper), 0);
        lv_obj_set_style_border_width(editor, split ? 1 : 0, 0);
        lv_obj_set_style_border_side(editor, LV_BORDER_SIDE_RIGHT, 0);
        lv_obj_set_style_border_color(editor, lv_color_hex(t->line), 0);
        lv_obj_set_style_outline_width(editor, 0, LV_STATE_FOCUSED);
        lv_obj_set_style_text_line_space(editor, 7, 0);
        lv_obj_set_style_text_font(editor, app->store.fonts.body, 0);
        lv_obj_set_style_text_color(editor, lv_color_hex(t->ink), 0);
        lv_obj_set_style_bg_color(editor, lv_color_hex(t->selection), LV_PART_SELECTED);
        lv_obj_set_style_bg_opa(editor, LV_OPA_20, LV_PART_SELECTED);
        lv_obj_set_style_text_color(editor, lv_color_hex(t->ink), LV_PART_SELECTED);
        lv_obj_set_style_border_color(editor, lv_color_hex(t->accent), LV_PART_CURSOR);
        show_content(app);
    }
    if (app->tab->mode != SOURCE_MODE) {
        app->paper = panel(frame, lv_pct(split ? 50 : 100), lv_pct(100));
        lv_obj_align(app->paper, LV_ALIGN_TOP_RIGHT, 0, 0);
        lv_obj_set_scrollable(app->paper, true);
        lv_obj_set_scroll_dir(app->paper, LV_DIR_VER);
        lv_obj_set_style_pad_hor(app->paper, 22, 0);
        lv_obj_set_style_pad_bottom(app->paper, 120, 0);
        lv_obj_t *doc = panel(app->paper, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_style_max_width(doc, 780, 0);
        lv_obj_set_flex_flow(doc, LV_FLEX_FLOW_COLUMN);
        lv_obj_align(doc, LV_ALIGN_TOP_MID, -5, 53);
        app->document = doc;
        if (!split) {
            paper_attach(app);
        }
    }
    update_preview(app);
    lv_obj_update_layout(frame);
    if (app->paper) {
        lv_obj_scroll_to_y(app->paper, app->tab->scroll, LV_ANIM_OFF);
        if (!split) {
            paper_reveal(app);
        }
    }
    if (app->editor) {
        lv_obj_scroll_to_y(app->editor, app->tab->source_scroll, LV_ANIM_OFF);
    }
}

void show_shell(VerseApp *app)
{
    lv_obj_t *screen = app->screen;
    lv_obj_clean(screen);
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_user_data(screen, app);
    app->editor = app->document = app->paper = app->side = NULL;
    app->status = app->stats = NULL;
    app->dragging = false;
    app->goal_x = -1;
    app->surrogate = 0;
    app->preview = false;
    VerseTheme *t = &app->theme;
    fill(screen, t->chrome, 0);
    lv_obj_set_style_bg_color(screen,
        lv_color_mix(lv_color_hex(t->accent), lv_color_hex(t->chrome), 15), 0);
    lv_obj_set_style_bg_grad_color(screen, lv_color_hex(t->chrome), 0);
    lv_obj_set_style_bg_grad_stop(screen, 100, 0);
    lv_obj_set_style_bg_grad_dir(screen, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_bg_main_stop(screen, 0, 0);
    int side = app->sidebar && !app->focus_mode ? 264 : 0;
    top_bar(app, side);
    if (side) {
        sidebar(app);
    }
    lv_obj_t *frame = panel(screen, lv_obj_get_width(screen) - side - 8,
                            lv_obj_get_height(screen) - 54);
    lv_obj_set_pos(frame, side, 46);
    fill(frame, t->paper, 12);
    lift(frame, t, 22);
    lv_obj_set_style_clip_corner(frame, true, 0);
    if (app->tab) {
        lv_obj_t *foot = panel(frame, lv_pct(100), 28);
        lv_obj_align(foot, LV_ALIGN_BOTTOM_LEFT, 0, 0);
        lv_obj_set_style_border_width(foot, 1, 0);
        lv_obj_set_style_border_side(foot, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(foot, lv_color_hex(t->line), 0);
        app->status = label(foot, "", app->store.fonts.caption, t->muted);
        lv_obj_set_width(app->status, 150);
        lv_obj_align(app->status, LV_ALIGN_LEFT_MID, 14, 0);
        app->stats = label(foot, "", app->store.fonts.caption, t->muted);
        lv_obj_align(app->stats, LV_ALIGN_RIGHT_MID, -228, 0);
        lv_obj_t *format = label(foot, app->tab->note.crlf ? "CRLF" : "LF",
                                 app->store.fonts.caption, t->muted);
        lv_obj_align(format, LV_ALIGN_RIGHT_MID, -174, 0);
        lv_obj_t *encoding = label(foot, "UTF-8", app->store.fonts.caption,
                                   t->muted);
        lv_obj_align(encoding, LV_ALIGN_RIGHT_MID, -118, 0);
        lv_obj_t *divider = panel(foot, 1, 16);
        fill(divider, t->line, 0);
        lv_obj_align(divider, LV_ALIGN_RIGHT_MID, -92, 0);
        lv_obj_t *focus = button(foot, STATUS_FOCUS, 28, 26);
        lv_obj_align(focus, LV_ALIGN_RIGHT_MID, -58, 0);
        glyph(focus, LV_SYMBOL_GPS, t->muted);
        if (app->focus_mode) {
            fill(focus, t->accent_soft, 6);
        }
        lv_obj_t *keyboard = button(foot, STATUS_KEYBOARD, 28, 26);
        lv_obj_align(keyboard, LV_ALIGN_RIGHT_MID, -18, 0);
        glyph(keyboard, LV_SYMBOL_KEYBOARD, t->muted);
        lv_obj_t *body = panel(frame, lv_pct(100), lv_obj_get_height(screen) - 84);
        page(app, body);
    } else {
        app->paper = frame;
        welcome(app);
    }
    if (app->menu) {
        popup(app);
    }
    lv_obj_invalidate(screen);
}
