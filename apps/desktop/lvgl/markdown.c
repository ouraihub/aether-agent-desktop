#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <lvgl/lvgl.h>

#include "markdown.h"
#include "paper.h"

#define VERSE_SOURCE_MAX 16383U
#define VERSE_TEXT_MAX (VERSE_SOURCE_MAX + 1U)
#define VERSE_CELL_MAX VERSE_TEXT_MAX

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

static bool table_line(const char *line, uint32_t length)
{
    bool pipe = false;
    for (uint32_t index = 0; index < length; index++) {
        if (line[index] == '|') {
            pipe = true;
            break;
        }
    }
    return pipe;
}

static bool table_separator(const char *line, uint32_t length)
{
    bool dash = false;
    for (uint32_t index = 0; index < length; index++) {
        char value = line[index];
        if (value == '-') {
            dash = true;
        } else if (value != '|' && value != ':' && !ascii_space(value)) {
            return false;
        }
    }
    return dash;
}

static uint32_t table_columns(const char *line, uint32_t length)
{
    uint32_t columns = 1;
    for (uint32_t index = 0; index < length; index++) {
        if (line[index] == '|') {
            columns++;
        }
    }
    if (length != 0 && line[0] == '|') {
        columns--;
    }
    if (length != 0 && line[length - 1] == '|' && columns > 0) {
        columns--;
    }
    return columns == 0 ? 1 : columns;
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

static void copy_table_cell(const char *line, uint32_t length, uint32_t wanted,
                            char *cell, uint32_t cell_size)
{
    uint32_t current = 0;
    uint32_t begin = 0;
    uint32_t end = length;
    if (begin < end && line[begin] == '|') {
        begin++;
    }
    if (end > begin && line[end - 1] == '|') {
        end--;
    }
    uint32_t cell_index = 0;
    uint32_t index = begin;
    while (true) {
        uint32_t part_end = index;
        while (part_end < end && line[part_end] != '|') {
            part_end++;
        }
        if (cell_index == wanted) {
            while (index < part_end && ascii_space(line[index])) {
                index++;
            }
            while (part_end > index && ascii_space(line[part_end - 1])) {
                part_end--;
            }
            current = part_end - index;
            if (current >= cell_size) {
                current = cell_size - 1;
            }
            memcpy(cell, line + index, current);
            cell[current] = '\0';
            return;
        }
        cell_index++;
        if (part_end == end) {
            break;
        }
        index = part_end + 1;
    }
    cell[0] = '\0';
}

static void add_table(lv_obj_t *document, const char *first,
                      const char *after, const VerseTheme *theme,
                      const VerseFonts *fonts)
{
    uint32_t rows = 0;
    uint32_t columns = 1;
    const char *line = first;
    while (line < after) {
        uint32_t length;
        const char *next = next_line(line, after, &length);
        if (!table_separator(line, length)) {
            rows++;
            uint32_t count = table_columns(line, length);
            if (count > columns) {
                columns = count;
            }
        }
        line = next;
    }
    if (rows == 0 || columns > 32 || rows > 2048 / columns) {
        lv_obj_t *notice = lv_label_create(document);
        lv_obj_set_style_text_font(notice, fonts->body, 0);
        lv_label_set_text(notice, "表格过大，请切换到源码查看");
        return;
    }
    lv_obj_t *table = lv_table_create(document);
    lv_obj_set_width(table, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(table, LV_PCT(100), 0);
    lv_obj_set_style_pad_all(table, 0, 0);
    lv_obj_set_style_radius(table, 7, 0);
    lv_obj_set_style_border_width(table, 1, 0);
    lv_obj_set_style_border_color(table, lv_color_hex(theme->strong), 0);
    lv_obj_set_height(table, LV_SIZE_CONTENT);
    lv_table_set_row_count(table, rows);
    lv_table_set_column_count(table, columns);
    lv_obj_set_style_bg_color(table, lv_color_hex(theme->paper), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(table, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(table, lv_color_hex(theme->paper), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(table, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_clickable(table, false);
    lv_obj_set_style_border_side(table, LV_BORDER_SIDE_FULL, LV_PART_ITEMS);
    lv_obj_set_style_border_width(table, 1, LV_PART_ITEMS);
    lv_obj_set_style_border_color(table, lv_color_hex(theme->strong), LV_PART_ITEMS);
    lv_obj_set_style_pad_left(table, 12, LV_PART_ITEMS);
    lv_obj_set_style_pad_right(table, 12, LV_PART_ITEMS);
    lv_obj_set_style_pad_top(table, 11, LV_PART_ITEMS);
    lv_obj_set_style_pad_bottom(table, 11, LV_PART_ITEMS);
    lv_obj_set_style_text_font(table, fonts->body, LV_PART_ITEMS);
    lv_obj_set_style_text_color(table, lv_color_hex(theme->ink), LV_PART_ITEMS);
    int32_t column_width = 87;
    for (uint32_t column = 0; column < columns; column++) {
        lv_table_set_column_width(table, column, column_width);
    }

    uint32_t row = 0;
    line = first;
    while (line < after && row < rows) {
        uint32_t length;
        const char *next = next_line(line, after, &length);
        if (!table_separator(line, length)) {
            for (uint32_t column = 0; column < columns; column++) {
                char cell[VERSE_CELL_MAX];
                copy_table_cell(line, length, column, cell, sizeof(cell));
                lv_table_set_cell_value(table, row, column, cell);
            }
            row++;
        }
        line = next;
    }
}

static void add_code_block(lv_obj_t *document, const char *first,
                           const char *after, const VerseTheme *theme,
                           const VerseFonts *fonts)
{
    lv_obj_t *code = make_block(document, 7, 7);
    lv_obj_set_style_bg_color(code, lv_color_hex(theme->code), 0);
    lv_obj_set_style_bg_opa(code, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(code, 10, 0);
    lv_obj_set_style_pad_left(code, 9, 0);
    lv_obj_set_style_pad_right(code, 9, 0);
    lv_obj_set_style_pad_top(code, 18, 0);
    lv_obj_set_style_pad_bottom(code, 17, 0);
    lv_obj_set_style_pad_row(code, 7, 0);
    lv_obj_set_style_margin_bottom(code, 8, 0);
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

static void add_list_item(lv_obj_t *document, const char *line, uint32_t length,
                          uint32_t number, const VerseTheme *theme,
                          const VerseFonts *fonts)
{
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
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_t *bullet_label = lv_label_create(row);
    if (ordered) {
        lv_label_set_text_fmt(bullet_label, "%u.", (unsigned)number);
    } else if (length >= prefix + 4 && line[prefix] == '[' &&
               line[prefix + 2] == ']' && line[prefix + 3] == ' ') {
        lv_label_set_text(bullet_label, line[prefix + 1] == ' ' ? "□" : "✓");
        prefix += 4;
    } else {
        lv_label_set_text(bullet_label, "•");
    }
    lv_obj_set_width(bullet_label, ordered ? 22 : prefix > 2 ? 18 : 11);
    lv_obj_set_style_text_font(bullet_label, fonts->body, 0);
    lv_obj_set_style_text_color(bullet_label, lv_color_hex(theme->accent), 0);
    verse_inline(row, line + prefix, length - prefix,
               fonts->body, fonts->bold,
               theme->ink, theme, fonts->code);
    lv_obj_set_flex_grow(lv_obj_get_child(row, -1), 1);
}

static void add_quote(lv_obj_t *document, const char *first, const char *after,
                      const VerseTheme *theme, const VerseFonts *fonts)
{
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
            verse_inline(quote, line + 2, length - 2,
                       fonts->body, fonts->bold,
                       theme->soft, theme, fonts->code);
        }
        line = next;
    }
}

void verse_markdown_render(lv_obj_t *document, const char *source,
                           const VerseTheme *theme, const VerseFonts *fonts)
{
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
        if (length >= 3 && memcmp(line, "```", 3) == 0) {
            const char *code_first = next;
            const char *code_line = code_first;
            const char *code_after = end;
            next = end;
            while (code_line < end) {
                uint32_t code_length;
                const char *code_next = next_line(code_line, end, &code_length);
                if (code_length >= 3 && memcmp(code_line, "```", 3) == 0) {
                    code_after = code_line;
                    next = code_next;
                    break;
                }
                code_line = code_next;
            }
            add_code_block(document, code_first, code_after, theme, fonts);
            line = next;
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
            add_quote(document, line, block_after, theme, fonts);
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
                add_list_item(document, list_line, list_length, number,
                              theme, fonts);
                number++;
                list_line = list_next;
            }
            line = list_line;
            continue;
        }
        uint32_t sep_length = 0;
        if (table_line(line, length) && next < end) {
            next_line(next, end, &sep_length);
        }
        if (sep_length && table_separator(next, sep_length) &&
            table_columns(next, sep_length) == table_columns(line, length)) {
            const char *table_after = next;
            while (table_after < end) {
                uint32_t table_length;
                const char *table_next = next_line(table_after, end, &table_length);
                if (!table_line(table_after, table_length)) {
                    break;
                }
                table_after = table_next;
            }
            add_table(document, line, table_after, theme, fonts);
            line = table_after;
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
                           heading_font,
                           fonts->bold, theme->ink, theme, fonts->code);
                line = next;
                continue;
            }
        }
        lv_obj_t *block = make_block(document, 2, 7);
        verse_inline(block, line, length, fonts->body, fonts->bold,
                     theme->ink, theme, fonts->code);
        line = next;
    }
    if (!source_size || end[-1] == '\n') {
        add_gap(document, end);
    }
}
