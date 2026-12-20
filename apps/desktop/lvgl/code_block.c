#include "shell.h"

#include <string.h>

static void copy_code_block(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_current_target(event);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(target));
    const char *first = lv_obj_get_user_data(target);
    const char *after = lv_obj_get_user_data(
        lv_obj_get_parent(lv_obj_get_parent(target)));
    if (first < after) {
        copy_text(app->window, first, (int)(after - first));
    }
}

void verse_code_block(lv_obj_t *document, const char *first, const char *after,
                      const char *language, const VerseInlineView *view)
{
    const VerseTheme *theme = view->theme;
    const VerseFonts *fonts = view->fonts;
    lv_obj_t *code = shell_panel(document, LV_PCT(100), LV_SIZE_CONTENT);
    shell_fill(code, theme->code, 10);
    lv_obj_set_flex_flow(code, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_left(code, 9, 0);
    lv_obj_set_style_pad_right(code, 9, 0);
    lv_obj_set_style_pad_top(code, 8, 0);
    lv_obj_set_style_pad_bottom(code, 17, 0);
    lv_obj_set_style_pad_row(code, 7, 0);
    lv_obj_set_style_margin_bottom(code, 8, 0);
    lv_obj_t *header = shell_panel(code, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_t *language_label = shell_label(header,
        language[0] ? language : "语言", fonts->caption, theme->muted);
    lv_obj_set_style_pad_right(language_label, 10, 0);
    lv_obj_t *copy = lv_button_create(header);
    lv_obj_set_size(copy, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(copy, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(copy, 0, 0);
    lv_obj_set_style_pad_all(copy, 2, 0);
    shell_label(copy, "复制", fonts->caption, theme->accent);
    lv_obj_set_user_data(copy, (void *)first);
    lv_obj_set_user_data(code, (void *)after);
    lv_obj_add_event_cb(copy, copy_code_block, LV_EVENT_CLICKED, NULL);
    uint32_t number = 1;
    for (const char *line = first; line < after;) {
        const char *newline = memchr(line, '\n', (size_t)(after - line));
        const char *end = newline ? newline : after;
        if (line < end && end[-1] == '\r') {
            --end;
        }
        lv_obj_t *row = shell_panel(code, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(row, 8, 0);
        verse_code_line(row, line, (uint32_t)(end - line), number++,
                         theme, fonts);
        line = newline ? newline + 1 : after;
    }
}
