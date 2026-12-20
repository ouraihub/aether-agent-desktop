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

typedef struct InlinePaint {
    const lv_font_t *font;
    uint32_t color, background;
    lv_text_decor_t decor;
    lv_opa_t background_opa;
} InlinePaint;

static void append_span(lv_obj_t *group, const char *text, uint32_t length,
                        InlinePaint paint)
{
    if (paper_span(group, text, length, paint.font, paint.color, paint.decor,
                   paint.background, paint.background_opa)) {
        return;
    }
    while (length != 0) {
        uint32_t part = length > 1023U ? 1023U : length;
        while (part && part < length && (text[part] & 0xc0) == 0x80) {
            --part;
        }
        char buffer[1024];
        memcpy(buffer, text, part);
        buffer[part] = '\0';
        lv_span_t *span = lv_spangroup_add_span(group);
        lv_span_set_text(span, buffer);
        lv_style_t *style = lv_span_get_style(span);
        lv_style_set_text_font(style, paint.font);
        lv_style_set_text_color(style, lv_color_hex(paint.color));
        lv_style_set_text_decor(style, paint.decor);
        if (paint.background_opa) {
            lv_style_set_bg_color(style, lv_color_hex(paint.background));
            lv_style_set_bg_opa(style, paint.background_opa);
        }
        text += part;
        length -= part;
    }
}

static InlinePaint paint_style(const VerseInlineView *view,
                               const lv_font_t *base, unsigned styles)
{
    const VerseFonts *fonts = view->fonts;
    const VerseTheme *theme = view->theme;
    InlinePaint paint = {.font = base, .color = theme->ink};
    if (styles & AETHER_MD_CODE) {
        paint.font = fonts->code;
        paint.background = theme->inline_code;
        paint.background_opa = LV_OPA_COVER;
    } else if (base == fonts->h1 || base == fonts->h2) {
        if (styles & AETHER_MD_ITALIC) {
            paint.font = base == fonts->h1 ? fonts->h1_italic : fonts->h2_italic;
        }
    } else if (styles & AETHER_MD_ITALIC) {
        paint.font = styles & AETHER_MD_BOLD ? fonts->bold_italic : fonts->italic;
    } else if (styles & AETHER_MD_BOLD) {
        paint.font = fonts->bold;
    }
    if (styles & AETHER_MD_HIGHLIGHT) {
        paint.background = theme->accent;
        paint.background_opa = LV_OPA_30;
    }
    unsigned decor = (styles & AETHER_MD_UNDERLINE ? LV_TEXT_DECOR_UNDERLINE : 0u) |
        (styles & AETHER_MD_STRIKE ? LV_TEXT_DECOR_STRIKETHROUGH : 0u);
    paint.decor = (lv_text_decor_t)decor;
    return paint;
}

void verse_inline(lv_obj_t *parent, const char *text, uint32_t length,
                  const VerseInlineView *view, const lv_font_t *base)
{
    lv_obj_t *group = lv_spangroup_create(parent);
    lv_obj_set_width(group, LV_PCT(100));
    lv_obj_set_height(group, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(group, base, 0);
    lv_obj_set_style_text_color(group, lv_color_hex(view->theme->ink), 0);
    lv_obj_set_style_text_line_space(group, 7, 0);
    lv_obj_set_style_pad_all(group, 0, 0);
    lv_obj_set_style_pad_right(group, 2, 0);
    lv_spangroup_set_overflow(group, LV_SPAN_OVERFLOW_CLIP);
    paper_line(group, text, length);

    size_t offset = (size_t)(text - view->source);
    for (uint32_t i = 0; i < length;) {
        unsigned styles;
        if (!aether_md_inline_glyph(view->model, offset + i, &styles)) {
            ++i;
            continue;
        }
        uint32_t begin = i++;
        unsigned next;
        while (i < length && aether_md_inline_glyph(view->model, offset + i, &next) &&
               next == styles) {
            ++i;
        }
        append_span(group, text + begin, i - begin, paint_style(view, base, styles));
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
                        (InlinePaint){.font = fonts->code, .color = theme->comment});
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
                    (InlinePaint){.font = fonts->code, .color = color});
    }
    lv_spangroup_refresh(group);
}

