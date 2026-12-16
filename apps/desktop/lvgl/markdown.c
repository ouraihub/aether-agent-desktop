#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <lvgl/lvgl.h>

#include "markdown.h"

static bool is_table_separator(const char *line, uint32_t length)
{
    bool has_dash = false;
    for (uint32_t index = 0; index < length; index++) {
        char value = line[index];
        if (value == '-') {
            has_dash = true;
        } else if (value != '|' && value != ':' && value != ' ') {
            return false;
        }
    }
    return has_dash;
}

static void add_line(lv_obj_t *document, const char *line, uint32_t length,
                     bool in_code, const VerseTheme *theme,
                     const lv_font_t *font)
{
    char text[2048];
    if (length >= sizeof(text)) {
        length = sizeof(text) - 1;
    }
    if (in_code) {
        memcpy(text, line, length);
        text[length] = '\0';
    } else {
        uint32_t source = 0;
        uint32_t target = 0;
        while (source < length && target < sizeof(text) - 1) {
            size_t marker = 0;
            if (source + 1 < length &&
                ((line[source] == '*' && line[source + 1] == '*') ||
                 (line[source] == '~' && line[source + 1] == '~'))) {
                marker = 2;
            } else if (line[source] == '`' || line[source] == '*') {
                marker = 1;
            }
            if (marker != 0) {
                source += (uint32_t)marker;
                continue;
            }
            text[target++] = line[source++];
        }
        text[target] = '\0';
    }

    uint32_t color = theme->ink;
    int32_t before = 4;
    int32_t after = 7;
    if (strncmp(text, "# ", 2) == 0 ||
        strncmp(text, "## ", 3) == 0) {
        size_t prefix = text[1] == '#' ? 3 : 2;
        memmove(text, text + prefix, strlen(text + prefix) + 1);
        before = prefix == 2 ? 10 : 7;
        after = 5;
    } else if (strncmp(text, "> ", 2) == 0) {
        color = theme->quote;
        memmove(text, text + 2, strlen(text + 2) + 1);
    } else if (strncmp(text, "- ", 2) == 0) {
        text[0] = '-';
        text[1] = ' ';
    } else if (text[0] == '|') {
        color = theme->muted;
    }

    if (in_code) {
        color = theme->ink;
    }

    if (text[0] == '\0') {
        lv_obj_t *gap = lv_obj_create(document);
        lv_obj_set_size(gap, LV_PCT(100), 12);
        lv_obj_set_style_bg_opa(gap, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(gap, 0, 0);
        return;
    }

    lv_obj_t *label = lv_label_create(document);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_line_space(label, 8, 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_pad_top(label, before, 0);
    lv_obj_set_style_pad_bottom(label, after, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    if (in_code || text[0] == '|') {
        lv_obj_set_style_bg_color(label, lv_color_hex(theme->code), 0);
        lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(label, 8, 0);
        lv_obj_set_style_radius(label, 5, 0);
    }
}

void verse_markdown_render(lv_obj_t *document, const char *source,
                           const VerseTheme *theme, const lv_font_t *font)
{
    lv_obj_clean(document);
    const char *line = source;
    const char *end = source + strlen(source);
    bool fenced = false;
    while (line < end) {
        const char *next = memchr(line, '\n', (size_t)(end - line));
        const char *line_end = next != NULL ? next : end;
        size_t length = (size_t)(line_end - line);
        if (length > 0 && line[length - 1] == '\r') {
            length--;
        }
        if (length >= 3 && memcmp(line, "```", 3) == 0) {
            fenced = !fenced;
            line = next != NULL ? next + 1 : end;
            continue;
        }
        if (!fenced && is_table_separator(line, (uint32_t)length)) {
            line = next != NULL ? next + 1 : end;
            continue;
        }
        add_line(document, line, (uint32_t)length, fenced, theme, font);
        line = next != NULL ? next + 1 : end;
    }
}
