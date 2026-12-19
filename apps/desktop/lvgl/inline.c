#include "markdown.h"
#include "paper.h"
#include <string.h>

static bool ascii_digit(char value)
{
    return value >= '0' && value <= '9';
}

static bool ascii_identifier(char value)
{
    return (value >= 'a' && value <= 'z') ||
           (value >= 'A' && value <= 'Z') ||
           (value >= '0' && value <= '9') || value == '_';
}

static void style_span(lv_span_t *span, const lv_font_t *font, uint32_t color,
                       lv_text_decor_t decor, bool inline_code,
                       const VerseTheme *theme)
{
    lv_style_t *style = lv_span_get_style(span);
    lv_style_set_text_font(style, font);
    lv_style_set_text_color(style, lv_color_hex(color));
    if (decor != LV_TEXT_DECOR_NONE) {
        lv_style_set_text_decor(style, decor);
    }
    if (inline_code) {
        lv_style_set_bg_color(style, lv_color_hex(theme->inline_code));
        lv_style_set_bg_opa(style, LV_OPA_COVER);
        lv_style_set_radius(style, 3);
    }
}

static void append_span(lv_obj_t *group, const char *text, uint32_t length,
                        const lv_font_t *font, uint32_t color, lv_text_decor_t decor,
                        bool inline_code, const VerseTheme *theme)
{
    if (paper_span(group, text, length, font, color, decor, inline_code)) {
        return;
    }
    while (length != 0) {
        uint32_t part = length > 1023U ? 1023U : length;
        while (part && part < length && (text[part] & 0xc0) == 0x80) {
            --part;
        }
        if (!part) {
            return;
        }
        char buffer[1024];
        memcpy(buffer, text, part);
        buffer[part] = '\0';
        lv_span_t *span = lv_spangroup_add_span(group);
        lv_span_set_text(span, buffer);
        style_span(span, font, color, decor, inline_code, theme);
        text += part;
        length -= part;
    }
}

static bool starts_at(const char *text, uint32_t length, uint32_t offset,
                      const char *needle, uint32_t needle_length)
{
    return offset + needle_length <= length &&
           memcmp(text + offset, needle, needle_length) == 0;
}

static uint32_t find_marker(const char *text, uint32_t length, uint32_t start,
                            const char *marker, uint32_t marker_length)
{
    for (uint32_t index = start; index + marker_length <= length; index++) {
        if (memcmp(text + index, marker, marker_length) == 0) {
            return index;
        }
    }
    return length;
}

void verse_inline(lv_obj_t *parent, const char *text, uint32_t length,
                       const lv_font_t *font, const lv_font_t *bold_font,
                       uint32_t color, const VerseTheme *theme, const lv_font_t *mono)
{
    lv_obj_t *group = lv_spangroup_create(parent);
    lv_obj_set_width(group, LV_PCT(100));
    lv_obj_set_height(group, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(group, font, 0);
    lv_obj_set_style_text_color(group, lv_color_hex(color), 0);
    lv_obj_set_style_text_line_space(group, 7, 0);
    lv_obj_set_style_pad_all(group, 0, 0);
    lv_obj_set_style_pad_right(group, 2, 0);
    lv_spangroup_set_overflow(group, LV_SPAN_OVERFLOW_CLIP);
    paper_line(group, text, length);

    uint32_t index = 0;
    uint32_t plain = 0;
    while (index < length) {
        const char *marker = NULL;
        uint32_t marker_length = 0;
        bool underline = starts_at(text, length, index, "<u>", 3);
        if (underline) {
            marker = "<u>";
            marker_length = 3;
        } else if (starts_at(text, length, index, "**", 2)) {
            marker = "**";
            marker_length = 2;
        } else if (text[index] == '`') {
            marker = "`";
            marker_length = 1;
        } else if (starts_at(text, length, index, "~~", 2)) {
            marker = "~~";
            marker_length = 2;
        } else if (starts_at(text, length, index, "==", 2)) {
            marker = "==";
            marker_length = 2;
        } else if (text[index] == '*') {
            marker = "*";
            marker_length = 1;
        }
        if (marker == NULL) {
            index++;
            continue;
        }
        uint32_t end_length = underline ? 4 : marker_length;
        uint32_t close = find_marker(text, length, index + marker_length,
                                     underline ? "</u>" : marker, end_length);
        if (close == length || close == index + marker_length) {
            index++;
            continue;
        }
        if (index > plain) {
            append_span(group, text + plain, index - plain, font, color,
                        false, false, theme);
        }
        bool code = marker[0] == '`';
        lv_text_decor_t decor = underline ? LV_TEXT_DECOR_UNDERLINE :
            marker[0] == '~' ? LV_TEXT_DECOR_STRIKETHROUGH : LV_TEXT_DECOR_NONE;
        const lv_font_t *span_font = font;
        uint32_t span_color = color;
        if (marker_length == 2 && marker[0] == '*') {
            span_font = bold_font != NULL ? bold_font : font;
        }
        if (marker[0] == '=' || (marker_length == 1 && marker[0] == '*')) {
            span_color = theme->accent;
        }
        if (code) {
            span_font = mono;
            span_color = theme->ink;
        }
        append_span(group, text + index + marker_length,
                    close - index - marker_length, span_font, span_color,
                    decor, code, theme);
        index = close + end_length;
        plain = index;
    }
    if (plain < length) {
        append_span(group, text + plain, length - plain, font, color,
                    false, false, theme);
    }
    lv_spangroup_refresh(group);
}

static bool keyword(const char *text, uint32_t length)
{
    static const char *const words[] = {
        "const", "let", "var", "function", "return", "if", "else",
        "for", "while", "new", "class", "import", "from", "export",
        "true", "false", "null"
    };
    for (uint32_t index = 0; index < sizeof(words) / sizeof(words[0]); index++) {
        if (strlen(words[index]) == length && memcmp(words[index], text, length) == 0) {
            return true;
        }
    }
    return false;
}

void verse_code_line(lv_obj_t *row, const char *line, uint32_t length,
                          uint32_t number, const VerseTheme *theme,
                          const VerseFonts *fonts)
{
    lv_obj_t *number_label = lv_label_create(row);
    lv_label_set_text_fmt(number_label, "%u", (unsigned)number);
    lv_obj_set_width(number_label, 32);
    lv_obj_set_style_text_font(number_label, fonts->caption, 0);
    lv_obj_set_style_text_color(number_label, lv_color_hex(theme->muted), 0);
    lv_obj_set_style_text_align(number_label, LV_TEXT_ALIGN_RIGHT, 0);

    lv_obj_t *group = lv_spangroup_create(row);
    lv_obj_set_width(group, 1);
    lv_obj_set_flex_grow(group, 1);
    lv_obj_set_height(group, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(group, fonts->code, 0);
    lv_obj_set_style_text_color(group, lv_color_hex(theme->code_ink), 0);
    lv_obj_set_style_text_line_space(group, 4, 0);
    lv_spangroup_set_overflow(group, LV_SPAN_OVERFLOW_CLIP);
    paper_line(group, line, length);

    uint32_t index = 0;
    while (index < length) {
        uint32_t begin = index;
        uint32_t color = theme->code_ink;
        if ((line[index] == '/' && index + 1 < length && line[index + 1] == '/') ||
            line[index] == '#') {
            append_span(group, line + index, length - index,
                        fonts->code, theme->comment,
                        false, false, theme);
            break;
        }
        if (line[index] == '"' || line[index] == '\'') {
            char quote = line[index++];
            while (index < length) {
                if (line[index] == '\\' && index + 1 < length) {
                    index += 2;
                } else if (line[index++] == quote) {
                    break;
                }
            }
            color = theme->string;
        } else if (ascii_digit(line[index])) {
            while (index < length && (ascii_digit(line[index]) || line[index] == '.')) {
                index++;
            }
            color = theme->number;
        } else if (ascii_identifier(line[index]) &&
                   !(line[index] >= '0' && line[index] <= '9')) {
            index++;
            while (index < length && ascii_identifier(line[index])) {
                index++;
            }
            if (keyword(line + begin, index - begin)) {
                color = theme->keyword;
            } else {
                uint32_t look = index;
                while (look < length && (line[look] == ' ' || line[look] == '\t')) {
                    look++;
                }
                color = look < length && line[look] == '(' ? theme->function : theme->code_ink;
            }
        } else {
            index++;
            while (index < length &&
                   line[index] != '"' && line[index] != '\'' &&
                   !ascii_digit(line[index]) && !ascii_identifier(line[index]) &&
                   !(line[index] == '/' && index + 1 < length && line[index + 1] == '/')) {
                index++;
            }
        }
        append_span(group, line + begin, index - begin,
                    fonts->code, color,
                    false, false, theme);
    }
    lv_spangroup_refresh(group);
}

