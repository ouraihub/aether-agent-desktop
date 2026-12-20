#include "shell.h"
#include "icons.h"

#define VERSE_DOCUMENT_MAX_WIDTH 780
#define VERSE_DOCUMENT_INSET 25
#define VERSE_DOCUMENT_TOP 53

static int32_t document_margin(int32_t width)
{
    return width > VERSE_DOCUMENT_MAX_WIDTH ?
        (width - VERSE_DOCUMENT_MAX_WIDTH) / 2 : 0;
}

static int32_t document_inset(int32_t width)
{
    return document_margin(width) + VERSE_DOCUMENT_INSET;
}

static void format_bar(VerseApp *app)
{
    static const Command items[] = {
        BOLD, ITALIC, UNDERLINE, STRIKE, INLINE_CODE, HIGHLIGHT,
        LINK, FORMULA_INLINE, CLEAR_STYLE,
    };
    const int32_t inset = 5, button = 30, gap = 2, separator = 8;
    const int32_t count = sizeof(items) / sizeof(items[0]);
    int32_t width = 2 * inset + count * button + (count - 1) * gap + separator;
    lv_obj_t *bar = shell_panel(app->screen, width, 40);
    app->format = bar;
    shell_fill(bar, app->theme.raised, 11);
    shell_lift(bar, &app->theme, 16);
    lv_obj_set_style_border_color(bar, lv_color_hex(app->theme.strong), 0);
    lv_obj_set_style_shadow_offset_y(bar, 5, 0);
    lv_obj_set_clickable(bar, true);
    lv_obj_set_hidden(bar, true);
    int32_t x = inset;
    for (int32_t i = 0; i < count; ++i) {
        if (items[i] == LINK) {
            lv_obj_t *rule = shell_panel(bar, 1, 18);
            lv_obj_set_pos(rule, x + 3, 11);
            shell_fill(rule, app->theme.line, 0);
            x += separator;
        }
        static const char *const tips[] = {"加粗", "斜体", "下划线", "删除线",
                                           "行内代码", "高亮", "插入链接",
                                           "内联公式", "删除样式"};
        lv_obj_t *item = shell_button(bar, items[i], button, 30);
        lv_obj_set_user_data(item, (void *)(uintptr_t)items[i]);
        shell_tooltip(item, tips[i]);
        lv_obj_set_click_focusable(item, false);
        lv_obj_set_pos(item, x, 5);
        (void)verse_icon(item, inline_format_icon(items[i]), app->theme.soft);
        x += button + gap;
    }
}

static void source_editor(VerseApp *app, lv_obj_t *frame, int32_t width,
                          int32_t height, int32_t top, bool split)
{
    const VerseTheme *theme = &app->theme;
    lv_obj_t *editor = lv_textarea_create(frame);
    app->editor = editor;
    lv_obj_set_size(editor, width, height);
    lv_obj_set_pos(editor, 0, top);
    lv_obj_set_style_radius(editor, 0, 0);
    lv_obj_set_style_pad_top(editor, VERSE_DOCUMENT_INSET, 0);
    lv_obj_set_style_pad_bottom(editor, VERSE_DOCUMENT_INSET, 0);
    lv_obj_set_style_pad_left(editor, document_inset(width), 0);
    lv_obj_set_style_pad_right(editor, document_inset(width), 0);
    lv_obj_t *label = lv_textarea_get_label(editor);
    lv_obj_set_style_pad_top(label, 0, 0);
    lv_obj_set_style_pad_bottom(label, 0, 0);
    lv_obj_set_style_pad_left(label, 0, 0);
    lv_obj_set_style_pad_right(label, 0, 0);
    lv_obj_set_style_bg_color(editor, lv_color_hex(theme->paper), 0);
    lv_obj_set_style_border_width(editor, split ? 1 : 0, 0);
    lv_obj_set_style_border_side(editor, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_border_color(editor, lv_color_hex(theme->line), 0);
    lv_obj_set_style_outline_width(editor, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_text_line_space(editor, 7, 0);
    lv_obj_set_style_text_font(editor, app->store.fonts.body, 0);
    lv_obj_set_style_text_color(editor, lv_color_hex(theme->ink), 0);
    lv_obj_set_style_bg_color(editor, lv_color_hex(theme->selection),
                              LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(editor, LV_OPA_20, LV_PART_SELECTED);
    lv_obj_set_style_text_color(editor, lv_color_hex(theme->ink), LV_PART_SELECTED);
    lv_obj_set_style_border_color(editor, lv_color_hex(theme->accent), LV_PART_CURSOR);
    lv_obj_set_disabled(editor, app->read_only);
    show_content(app);
}

static void paper_page(VerseApp *app, lv_obj_t *frame, int32_t width,
                       int32_t height, int32_t top, int32_t left, bool split)
{
    app->paper = shell_panel(frame, width, height);
    lv_obj_set_pos(app->paper, left, top);
    lv_obj_set_scrollable(app->paper, true);
    lv_obj_set_scroll_dir(app->paper, LV_DIR_VER);
    lv_obj_set_style_pad_hor(app->paper, 0, 0);
    lv_obj_set_style_pad_bottom(app->paper, 120, 0);
    int32_t doc_width = LV_MIN(width, VERSE_DOCUMENT_MAX_WIDTH);
    lv_obj_t *doc = shell_panel(app->paper, doc_width, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_left(doc, VERSE_DOCUMENT_INSET, 0);
    lv_obj_set_style_pad_right(doc, VERSE_DOCUMENT_INSET, 0);
    lv_obj_set_flex_flow(doc, LV_FLEX_FLOW_COLUMN);
    lv_obj_align(doc, LV_ALIGN_TOP_MID, 0, VERSE_DOCUMENT_TOP);
    app->document = doc;
    if (!split) {
        paper_attach(app);
    }
}

void document_page(VerseApp *app, lv_obj_t *frame)
{
    lv_obj_update_layout(lv_obj_get_parent(frame));
    int32_t width = lv_obj_get_width(frame);
    int32_t height = lv_obj_get_height(frame);
    if (width <= 0 || height <= 0) {
        return;
    }
    int32_t top = app->toolbar ? editor_toolbar_height(app, width) : 0;
    if (app->toolbar) {
        lv_obj_t *toolbar = shell_panel(frame, lv_pct(100), top);
        editor_toolbar(app, toolbar, width);
    }
    format_bar(app);
    bool split = app->tab->mode == SPLIT_MODE;
    int32_t column = split ? width / 2 : width;
    if (app->tab->mode != READ_MODE) {
        source_editor(app, frame, column, height - top, top, split);
    }
    if (app->tab->mode != SOURCE_MODE) {
        int32_t left = split ? column : 0;
        paper_page(app, frame, width - left, height - top, top, left, split);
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
        lv_point_t end;
        lv_obj_get_scroll_end(app->editor, &end);
        int32_t scroll = LV_CLAMP(0, app->tab->source_scroll, end.y);
        lv_obj_scroll_to_y(app->editor, scroll, LV_ANIM_OFF);
        app->tab->source_scroll = scroll;
    }
}
