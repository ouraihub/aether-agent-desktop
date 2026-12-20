#include "shell.h"
#include "icons.h"

typedef struct ToolbarButton {
    Command action;
    const char *icon;
    bool divider;
} ToolbarButton;

static const ToolbarButton buttons[] = {
    {UNDO, "undo", false}, {REDO, "redo", false},
    {PARAGRAPH, "paragraph", true}, {BOLD, NULL, false},
    {ITALIC, NULL, false}, {UNDERLINE, NULL, false},
    {STRIKE, NULL, false}, {INLINE_CODE, NULL, false},
    {HIGHLIGHT, NULL, false}, {BULLET, "list", true},
    {NUMBERED, "list-ordered", false}, {TASK_LIST, "list-todo", false},
    {QUOTE, "quote", false}, {LINK, NULL, true},
    {IMAGE, "image", false}, {INSERT_TABLE, "table", false},
    {CODE_BLOCK, "square-code", false}, {FORMULA_BLOCK, "sigma", false},
    {MERMAID_BLOCK, "mermaid", true}, {HORIZONTAL_RULE, "minus", false}
};

static bool enabled(const VerseApp *app, Command action)
{
    if (!app->tab || app->read_only) {
        return false;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    if (action == UNDO || action == REDO) {
        return action == UNDO ? note->index > 0 : note->index < note->last;
    }
    if ((action >= BOLD && action <= HIGHLIGHT) || action == UNDERLINE) {
        if (!app->editor) {
            AetherMarkdownRevision *revision =
                &app->tab->note->history[app->tab->note->index];
            return revision->cursor != revision->anchor;
        }
        lv_obj_t *label = lv_textarea_get_label(app->editor);
        uint32_t first = lv_label_get_text_selection_start(label);
        uint32_t last = lv_label_get_text_selection_end(label);
        return first != last && first != LV_LABEL_TEXT_SELECTION_OFF &&
               last != LV_LABEL_TEXT_SELECTION_OFF;
    }
    return true;
}

static void update_buttons(VerseApp *app, lv_obj_t *bar, AetherMdFormatState state)
{
    uint32_t count = lv_obj_get_child_count(bar);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_t *button = lv_obj_get_child(bar, (int32_t)i);
        Command action = (Command)(uintptr_t)lv_obj_get_user_data(button);
        if (action == NONE) {
            continue;
        }
        unsigned style = (unsigned)inline_style(action);
        bool available = style ? (state.available & style) != 0 :
                         action == CLEAR_STYLE ? state.clear : enabled(app, action);
        format_button_state(app, button, available, (state.active & style) != 0);
        if (action == PARAGRAPH && lv_obj_get_child_count(button) == 2) {
            lv_obj_set_style_text_color(lv_obj_get_child(button, 1),
                lv_color_hex(available ? app->theme.soft : app->theme.muted), 0);
        }
    }
}

void editor_toolbar_update(VerseApp *app)
{
    bool floating = app->format && !lv_obj_is_hidden(app->format);
    if (!app->editor_tools && !floating) {
        return;
    }
    AetherMdFormatState state = format_state(app);
    if (app->editor_tools) {
        update_buttons(app, app->editor_tools, state);
    }
    if (floating) {
        update_buttons(app, app->format, state);
    }
}

static void show_levels(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_current_target(event);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(button));
    if (app->paragraph_popup) {
        lv_obj_delete(app->paragraph_popup);
        app->paragraph_popup = NULL;
        return;
    }
    static const char *const levels[] = {
        "段落", "一级标题", "二级标题", "三级标题", "四级标题",
        "五级标题", "六级标题"
    };
    lv_area_t anchor;
    lv_obj_get_coords(button, &anchor);
    app->paragraph_popup = shell_button(app->screen, DISMISS,
                                       LV_PCT(100), LV_PCT(100));
    lv_obj_remove_style_all(app->paragraph_popup);
    lv_obj_set_size(app->paragraph_popup, LV_PCT(100), LV_PCT(100));
    lv_obj_t *panel = shell_panel(app->paragraph_popup, 200, 199);
    lv_obj_set_clickable(panel, true);
    lv_obj_set_pos(panel, LV_CLAMP(5, anchor.x1, app->width - 205),
                   LV_MIN(anchor.y2 + 4, app->height - 204));
    shell_fill(panel, app->theme.raised, 10);
    shell_lift(panel, &app->theme, 18);
    for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); ++i) {
        lv_obj_t *row = shell_button(panel, (Command)(PARAGRAPH + i), 188, 27);
        lv_obj_set_pos(row, 5, 5 + (int32_t)i * 27);
        lv_obj_t *label = shell_label(row, levels[i], app->store.fonts.ui,
                                      app->theme.ink);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 9, 0);
    }
}

static int32_t pixels(int32_t value, int32_t dpi)
{
    return MulDiv(value, dpi, 96);
}

static int32_t toolbar_dpi(const VerseApp *app, int32_t available)
{
    int32_t dpi = (int32_t)GetDpiForWindow(app->window);
    return available >= pixels(680, dpi) ? dpi : 0;
}

int32_t editor_toolbar_height(const VerseApp *app, int32_t available)
{
    int32_t dpi = toolbar_dpi(app, available);
    return dpi ? pixels(40, dpi) : 40;
}

void editor_toolbar(VerseApp *app, lv_obj_t *parent, int32_t available)
{
    app->editor_tools = parent;
    int32_t dpi = toolbar_dpi(app, available);
    int32_t x = 10;
    shell_fill(parent, app->theme.paper, 0);
    lv_obj_set_style_border_width(parent, 1, 0);
    lv_obj_set_style_border_side(parent, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(parent, lv_color_hex(app->theme.line), 0);
    lv_obj_set_scrollable(parent, true);
    lv_obj_set_scroll_dir(parent, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_OFF);
    for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i) {
        const ToolbarButton *item = &buttons[i];
        bool paragraph = item->action == PARAGRAPH;
        bool divider_before = dpi ? item->action == BOLD ||
            item->action == PARAGRAPH || item->action == BULLET ||
            item->action == LINK : item->divider;
        if (divider_before) {
            int32_t height = dpi ? pixels(16, dpi) : 20;
            lv_obj_t *divider = shell_panel(parent, 1, height);
            shell_fill(divider, app->theme.line, 0);
            if (dpi) {
                int32_t offset = item->action == PARAGRAPH ? 5 : 4;
                lv_obj_set_pos(divider, pixels(x + offset, dpi),
                               pixels(12, dpi));
                x += item->action == PARAGRAPH ? 13 : 12;
            } else {
                lv_obj_set_pos(divider, x + 12, 10);
                x += 23;
            }
        }
        int32_t width = dpi ? (paragraph ? 67 : 28) : (paragraph ? 68 : 34);
        int32_t left = dpi ? pixels(x, dpi) : x;
        int32_t height = dpi ? pixels(32, dpi) : 32;
        lv_obj_t *button = shell_button(parent, paragraph ? NONE : item->action,
                                        dpi ? pixels(x + width, dpi) - left : width,
                                        height);
        lv_obj_set_click_focusable(button, false);
        lv_obj_set_pos(button, left, dpi ? pixels(4, dpi) : 4);
        lv_obj_set_user_data(button, (void *)(uintptr_t)item->action);
        static const char *const tips[] = {
            [UNDO] = "撤销", [REDO] = "重做", [PARAGRAPH] = "段落",
            [BOLD] = "加粗", [ITALIC] = "斜体", [UNDERLINE] = "下划线",
            [STRIKE] = "删除线", [INLINE_CODE] = "行内代码",
            [HIGHLIGHT] = "高亮", [BULLET] = "无序列表",
            [NUMBERED] = "有序列表", [TASK_LIST] = "任务列表",
            [QUOTE] = "引用", [LINK] = "插入链接", [IMAGE] = "插入图片",
            [INSERT_TABLE] = "插入表格", [CODE_BLOCK] = "代码块",
            [FORMULA_BLOCK] = "公式块", [MERMAID_BLOCK] = "插入图表",
            [HORIZONTAL_RULE] = "水平分割线"
        };
        const char *tip = item->action < sizeof(tips) / sizeof(tips[0]) &&
                          tips[item->action] ? tips[item->action] : "工具";
        shell_tooltip(button, tip);
        const char *name = item->icon ? item->icon : inline_format_icon(item->action);
        lv_obj_t *icon = verse_icon(button, name, app->theme.soft);
        if (paragraph) {
            if (icon) {
                lv_obj_align(icon, LV_ALIGN_LEFT_MID, dpi ? pixels(8, dpi) : 8, 0);
            }
            lv_obj_t *label = shell_label(button, "段落", app->store.fonts.ui,
                                          app->theme.soft);
            lv_obj_align(label, LV_ALIGN_LEFT_MID, dpi ? pixels(29, dpi) : 33, 0);
            lv_obj_add_event_cb(button, show_levels, LV_EVENT_CLICKED, NULL);
        }
        x += width + 1;
    }
    editor_toolbar_update(app);
}
