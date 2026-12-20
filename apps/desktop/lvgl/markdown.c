#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <lvgl/lvgl.h>

#include "markdown.h"
#include "shell.h"
#include "paper.h"
#include "table_view.h"
#include "icons.h"

#define VERSE_SOURCE_MAX (AETHER_MARKDOWN_BYTES - 1U)

static uint32_t source_length(const char *source)
{
    uint32_t length = 0;
    while (length < VERSE_SOURCE_MAX && source[length] != '\0') {
        length++;
    }
    return length;
}

static bool ascii_space(char value)
{
    return value == ' ' || value == '\t';
}

static bool ascii_digit(char value)
{
    return value >= '0' && value <= '9';
}

static lv_obj_t *make_block(lv_obj_t *parent, int32_t top, int32_t bottom)
{
    lv_obj_t *block = lv_obj_create(parent);
    lv_obj_remove_style_all(block);
    lv_obj_set_scrollable(block, false);
    lv_obj_set_width(block, LV_PCT(100));
    lv_obj_set_height(block, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(block, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(block, 0, 0);
    lv_obj_set_style_pad_top(block, top, 0);
    lv_obj_set_style_pad_bottom(block, bottom, 0);
    lv_obj_set_style_pad_left(block, 0, 0);
    lv_obj_set_style_pad_right(block, 0, 0);
    lv_obj_set_flex_flow(block, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(block, 0, 0);
    return block;
}

static void add_gap(lv_obj_t *document, const char *line)
{
    lv_obj_t *gap = lv_obj_create(document);
    lv_obj_remove_style_all(gap);
    lv_obj_set_scrollable(gap, false);
    lv_obj_set_width(gap, LV_PCT(100));
    lv_obj_set_height(gap, 10);
    paper_line(gap, line, 0);
    lv_obj_set_style_bg_opa(gap, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(gap, 0, 0);
}
static void add_empty_placeholder(lv_obj_t *document,
                                  const VerseTheme *theme,
                                  const VerseFonts *fonts)
{
    lv_obj_t *block = make_block(document, 2, 7);
    lv_obj_t *label = lv_label_create(block);
    lv_label_set_text(label, "开始书写，或输入 / 插入内容");
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_text_font(label, fonts->body, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(theme->muted), 0);
    lv_obj_set_style_pad_left(label, 3, 0);
    lv_obj_set_clickable(label, false);
    lv_obj_set_style_text_font(block, fonts->body, 0);
    paper_line(block, "", 0);
}

static bool is_rule(const char *line, uint32_t length)
{
    uint32_t marks = 0;
    for (uint32_t index = 0; index < length; index++) {
        if (line[index] == '-' || line[index] == '*' || line[index] == '_') {
            marks++;
        } else if (!ascii_space(line[index])) {
            return false;
        }
    }
    return marks >= 3;
}

static const char *next_line(const char *line, const char *end,
                             uint32_t *length)
{
    const char *next = memchr(line, '\n', (size_t)(end - line));
    const char *line_end = next != NULL ? next : end;
    uint32_t size = (uint32_t)(line_end - line);
    if (size != 0 && line[size - 1] == '\r') {
        size--;
    }
    *length = size;
    return next != NULL ? next + 1 : end;
}

static void copy_code_block(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_target(event);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(target));
    const char *first = lv_obj_get_user_data(lv_event_get_target(event));
    const char *after = lv_obj_get_user_data(
        lv_obj_get_parent(lv_obj_get_parent(lv_event_get_target(event))));
    if (first < after) {
        copy_text(app->window, first, (int)(after - first));
    }
}

static void add_code_block(lv_obj_t *document, const char *first,
                           const char *after, const char *language,
                           const VerseInlineView *view)
{
    const VerseTheme *theme = view->theme;
    const VerseFonts *fonts = view->fonts;
    lv_obj_t *code = make_block(document, 7, 7);
    lv_obj_set_style_bg_color(code, lv_color_hex(theme->code), 0);
    lv_obj_set_style_bg_opa(code, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(code, 10, 0);
    lv_obj_set_style_pad_left(code, 9, 0);
    lv_obj_set_style_pad_right(code, 9, 0);
    lv_obj_set_style_pad_top(code, 8, 0);
    lv_obj_set_style_pad_bottom(code, 17, 0);
    lv_obj_set_style_pad_row(code, 7, 0);
    lv_obj_set_style_margin_bottom(code, 8, 0);
    lv_obj_t *header = make_block(code, 0, 5);
    lv_obj_set_width(header, LV_PCT(100));
    lv_obj_set_height(header, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_t *language_label = shell_label(header, language[0] ? language : "语言",
                                           fonts->caption, theme->muted);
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
    const char *line = first;
    uint32_t number = 1;
    while (line < after) {
        uint32_t length;
        const char *next = next_line(line, after, &length);
        lv_obj_t *row = make_block(code, 0, 0);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(row, 8, 0);
        verse_code_line(row, line, length, number, theme, fonts);
        number++;
        line = next;
    }
}

static void add_mermaid_block(lv_obj_t *document, const char *first,
                              const char *after, const VerseTheme *theme,
                              const VerseFonts *fonts)
{
    lv_obj_t *block = make_block(document, 10, 10);
    lv_obj_set_style_bg_color(block, lv_color_hex(theme->soft), 0);
    lv_obj_set_style_bg_opa(block, LV_OPA_20, 0);
    lv_obj_set_style_border_width(block, 1, 0);
    lv_obj_set_style_border_color(block, lv_color_hex(theme->accent), 0);
    lv_obj_set_style_radius(block, 10, 0);
    lv_obj_set_style_pad_left(block, 12, 0);
    lv_obj_set_style_pad_right(block, 12, 0);
    lv_obj_t *title = lv_label_create(block);
    lv_label_set_text(title, "Mermaid 图表");
    lv_obj_set_style_text_font(title, fonts->bold, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(theme->accent), 0);
    for (const char *line = first; line < after;) {
        uint32_t length;
        const char *next = next_line(line, after, &length);
        if (length) {
            lv_obj_t *text = lv_label_create(block);
            lv_label_set_text_fmt(text, "%.*s", (int)length, line);
            lv_obj_set_width(text, LV_PCT(100));
            lv_obj_set_style_text_font(text, fonts->code, 0);
            lv_obj_set_style_text_color(text, lv_color_hex(theme->ink), 0);
        }
        line = next;
    }
}

static void add_footnote_block(lv_obj_t *document, const char *line,
                               uint32_t length, const VerseTheme *theme,
                               const VerseFonts *fonts)
{
    lv_obj_t *block = make_block(document, 5, 5);
    lv_obj_set_style_bg_color(block, lv_color_hex(theme->soft), 0);
    lv_obj_set_style_bg_opa(block, LV_OPA_10, 0);
    lv_obj_set_style_border_side(block, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(block, 1, 0);
    lv_obj_set_style_border_color(block, lv_color_hex(theme->line), 0);
    lv_obj_t *text = lv_label_create(block);
    lv_label_set_text_fmt(text, "%.*s", (int)length, line);
    lv_obj_set_width(text, LV_PCT(100));
    lv_obj_set_style_text_font(text, fonts->caption, 0);
    lv_obj_set_style_text_color(text, lv_color_hex(theme->muted), 0);
}

static void add_callout_block(lv_obj_t *document, const char *first,
                              const char *after, const VerseInlineView *view)
{
    const VerseTheme *theme = view->theme;
    const VerseFonts *fonts = view->fonts;
    lv_obj_t *block = make_block(document, 8, 8);
    lv_obj_set_style_bg_color(block, lv_color_hex(theme->accent_soft), 0);
    lv_obj_set_style_bg_opa(block, LV_OPA_30, 0);
    lv_obj_set_style_border_side(block, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(block, 4, 0);
    lv_obj_set_style_border_color(block, lv_color_hex(theme->accent), 0);
    lv_obj_set_style_pad_left(block, 12, 0);
    for (const char *line = first; line < after;) {
        uint32_t length;
        const char *next = next_line(line, after, &length);
        if (length >= 2 && line[0] == '>' && line[1] == ' ') {
            verse_inline(block, line + 2, length - 2, view, fonts->body);
        }
        line = next;
    }
}

static bool list_prefix(const char *line, uint32_t length, uint32_t *prefix,
                        bool *ordered)
{
    if (length >= 2 && (line[0] == '-' || line[0] == '*' || line[0] == '+') &&
        ascii_space(line[1])) {
        *prefix = 2;
        *ordered = false;
        return true;
    }
    uint32_t index = 0;
    while (index < length && ascii_digit(line[index])) {
        index++;
    }
    if (index != 0 && index + 1 < length && line[index] == '.' &&
        ascii_space(line[index + 1])) {
        *prefix = index + 2;
        *ordered = true;
        return true;
    }
    return false;
}

static uint32_t scalar_offset(const char *source, const char *value)
{
    uint32_t result = 0;
    for (const char *p = source; p < value; ++p) {
        if ((*p & 0xc0) != 0x80) {
            ++result;
        }
    }
    return result;
}

static void add_list_item(lv_obj_t *document, const char *line, uint32_t length,
                          uint32_t number, const VerseInlineView *view)
{
    const char *source = view->source;
    const VerseTheme *theme = view->theme;
    const VerseFonts *fonts = view->fonts;
    uint32_t prefix;
    bool ordered;
    if (!list_prefix(line, length, &prefix, &ordered)) {
        return;
    }
    lv_obj_t *row = make_block(document, 0, 0);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_top(row, 1, 0);
    lv_obj_set_style_pad_bottom(row, 11, 0);
    lv_obj_set_style_pad_left(row, 6, 0);
    lv_obj_set_style_pad_right(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 8, 0);
    bool task = !ordered && length >= prefix + 4 && line[prefix] == '[' &&
                (line[prefix + 1] == ' ' || line[prefix + 1] == 'x' ||
                 line[prefix + 1] == 'X') && line[prefix + 2] == ']' &&
                line[prefix + 3] == ' ';
    if (task) {
        lv_obj_t *checkbox = lv_obj_create(row);
        lv_obj_remove_style_all(checkbox);
        lv_obj_set_size(checkbox, 17, 17);
        lv_obj_set_clickable(checkbox, true);
        lv_obj_set_user_flag(checkbox, 0, true);
        lv_obj_set_style_radius(checkbox, 5, 0);
        lv_obj_set_style_border_width(checkbox, 1, 0);
        bool checked = line[prefix + 1] == 'x' || line[prefix + 1] == 'X';
        lv_obj_set_style_border_color(checkbox, lv_color_hex(
            checked ? theme->accent : theme->muted), 0);
        lv_obj_set_style_bg_opa(checkbox, checked ? LV_OPA_COVER : LV_OPA_TRANSP,
                                0);
        lv_obj_set_style_bg_color(checkbox, lv_color_hex(theme->accent), 0);
        lv_obj_set_user_data(checkbox, (void *)(intptr_t)(
            scalar_offset(source, line) + prefix + 1));
        lv_obj_add_event_cb(checkbox, paper_task_checkbox, LV_EVENT_CLICKED,
                            NULL);
        if (checked) {
            lv_obj_t *check = verse_icon(checkbox, "check", theme->paper);
            if (check) {
                lv_obj_set_size(check, 14, 14);
                lv_obj_set_clickable(check, false);
                lv_obj_center(check);
            }
        }
        prefix += 4;
    } else {
        lv_obj_t *bullet_label = lv_label_create(row);
        if (ordered) {
            lv_label_set_text_fmt(bullet_label, "%u.", (unsigned)number);
        } else {
            lv_label_set_text(bullet_label, "•");
        }
        lv_obj_set_width(bullet_label, ordered ? 22 : 11);
        lv_obj_set_style_text_font(bullet_label, fonts->body, 0);
        lv_obj_set_style_text_color(bullet_label, lv_color_hex(theme->accent), 0);
    }
    verse_inline(row, line + prefix, length - prefix, view, fonts->body);
    lv_obj_set_flex_grow(lv_obj_get_child(row, -1), 1);
}

static void add_quote(lv_obj_t *document, const char *first, const char *after,
                      const VerseInlineView *view)
{
    const VerseTheme *theme = view->theme;
    const VerseFonts *fonts = view->fonts;
    lv_obj_t *quote = make_block(document, 5, 5);
    lv_obj_set_style_margin_bottom(quote, 8, 0);
    lv_obj_set_style_border_opa(quote, LV_OPA_50, 0);
    lv_obj_set_style_border_side(quote, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(quote, 3, 0);
    lv_obj_set_style_border_color(quote, lv_color_hex(theme->quote), 0);
    lv_obj_set_style_pad_left(quote, 18, 0);
    const char *line = first;
    while (line < after) {
        uint32_t length;
        const char *next = next_line(line, after, &length);
        if (length >= 2 && line[0] == '>' && ascii_space(line[1])) {
            verse_inline(quote, line + 2, length - 2, view, fonts->body);
        }
        line = next;
    }
}

void verse_markdown_render(lv_obj_t *document, const VerseInlineView *view)
{
    const char *source = view->source;
    const VerseTheme *theme = view->theme;
    const VerseFonts *fonts = view->fonts;
    lv_obj_clean(document);
    const uint32_t source_size = source_length(source);
    const char *end = source + source_size;
    const char *line = source;
    while (line < end) {
        uint32_t length;
        const char *next = next_line(line, end, &length);
        if (length == 0) {
            add_gap(document, line);
            line = next;
            continue;
        }
        AetherMarkdownFence fence;
        if (aether_markdown_fenced_block(line, end, &fence)) {
            if (fence.mermaid) {
                add_mermaid_block(document, fence.body, fence.close,
                                  theme, fonts);
            } else {
                const char *language = line + 3;
                uint32_t language_length = length > 3 ? length - 3 : 0;
                while (language_length && ascii_space(*language)) {
                    language++;
                    language_length--;
                }
                char label[32] = {0};
                uint32_t label_length = language_length < sizeof(label) - 1
                    ? language_length : (uint32_t)sizeof(label) - 1;
                memcpy(label, language, label_length);
                add_code_block(document, fence.body, fence.close, label, view);
            }
            line = fence.after;
            continue;
        }
        if (aether_markdown_block_kind(line, length) ==
            AETHER_MARKDOWN_BLOCK_FOOTNOTE) {
            add_footnote_block(document, line, length, theme, fonts);
            line = next;
            continue;
        }
        if (aether_markdown_block_kind(line, length) ==
            AETHER_MARKDOWN_BLOCK_CALLOUT) {
            const char *block_after = next;
            while (block_after < end) {
                uint32_t block_length;
                const char *block_next = next_line(block_after, end, &block_length);
                if (aether_markdown_block_kind(block_after, block_length) !=
                    AETHER_MARKDOWN_BLOCK_CALLOUT) {
                    break;
                }
                block_after = block_next;
            }
            add_callout_block(document, line, block_after, view);
            line = block_after;
            continue;
        }
        if (line[0] == '>' && length >= 2 && ascii_space(line[1])) {
            const char *block_after = next;
            while (block_after < end) {
                uint32_t block_length;
                const char *block_next = next_line(block_after, end, &block_length);
                if (block_length < 2 || block_after[0] != '>' ||
                    !ascii_space(block_after[1])) {
                    break;
                }
                block_after = block_next;
            }
            add_quote(document, line, block_after, view);
            line = block_after;
            continue;
        }
        uint32_t prefix;
        bool ordered;
        if (list_prefix(line, length, &prefix, &ordered)) {
            uint32_t number = 1;
            const char *list_line = line;
            while (list_line < end) {
                uint32_t list_length;
                const char *list_next = next_line(list_line, end, &list_length);
                bool list_ordered;
                uint32_t list_prefix_size;
                if (!list_prefix(list_line, list_length, &list_prefix_size,
                                 &list_ordered) || list_ordered != ordered) {
                    break;
                }
                add_list_item(document, list_line, list_length, number, view);
                number++;
                list_line = list_next;
            }
            line = list_line;
            continue;
        }
        AetherMarkdownTableBlock table;
        if (aether_markdown_table_block(line, end, &table)) {
            verse_table_view_add(document, source, line, &table, theme, fonts);
            line = table.after;
            continue;
        }
        if (is_rule(line, length)) {
            lv_obj_t *rule = lv_obj_create(document);
            lv_obj_set_width(rule, LV_PCT(100));
            lv_obj_set_height(rule, 1);
            lv_obj_set_style_bg_color(rule, lv_color_hex(theme->line), 0);
            lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(rule, 0, 0);
            lv_obj_set_style_margin_top(rule, 8, 0);
            lv_obj_set_style_margin_bottom(rule, 8, 0);
            line = next;
            continue;
        }
        if (line[0] == '#') {
            uint32_t level = 0;
            while (level < length && level < 6 && line[level] == '#') {
                level++;
            }
            if (level != 0 && level < length && ascii_space(line[level])) {
                uint32_t prefix_size = level + 1;
                const lv_font_t *heading_font = level == 1 ? fonts->h1 : fonts->h2;
                lv_obj_t *heading = make_block(document, level == 1 ? 0 : 24,
                                               level == 1 ? 4 : 0);
                verse_inline(heading, line + prefix_size, length - prefix_size,
                             view, heading_font);
                line = next;
                continue;
            }
        }
        lv_obj_t *block = make_block(document, 2, 7);
        verse_inline(block, line, length, view, fonts->body);
        line = next;
    }
    if (!source_size) {
        add_empty_placeholder(document, theme, fonts);
    } else if (end[-1] == '\n') {
        add_gap(document, end);
    }
}
