#include "table_view.h"

#include <string.h>

#define TABLE_COLUMN_WIDTH 87
#define TABLE_ROW_HEIGHT 42
#define TABLE_RADIUS 8
#define TABLE_CELL_LIMIT 2048

static int32_t row_height(lv_obj_t *table, uint32_t row)
{
    const lv_font_t *font = lv_obj_get_style_text_font(table, LV_PART_ITEMS);
    int32_t letter = lv_obj_get_style_text_letter_space(table, LV_PART_ITEMS);
    int32_t line = lv_obj_get_style_text_line_space(table, LV_PART_ITEMS);
    int32_t horizontal = lv_obj_get_style_pad_left(table, LV_PART_ITEMS) +
        lv_obj_get_style_pad_right(table, LV_PART_ITEMS);
    int32_t vertical = lv_obj_get_style_pad_top(table, LV_PART_ITEMS) +
        lv_obj_get_style_pad_bottom(table, LV_PART_ITEMS);
    int32_t height = lv_font_get_line_height(font);
    uint32_t columns = lv_table_get_column_count(table);
    for (uint32_t column = 0; column < columns; ++column) {
        const char *text = lv_table_get_cell_value(table, row, column);
        if (*text) {
            lv_point_t size;
            lv_text_get_size(&size, text, font, letter, line,
                lv_table_get_column_width(table, column) - horizontal,
                LV_TEXT_FLAG_NONE);
            height = LV_MAX(height, size.y);
        }
    }
    return LV_MAX(TABLE_ROW_HEIGHT, height + vertical);
}

static bool clip_area(lv_area_t *area, const lv_area_t *bounds)
{
    area->x1 = LV_MAX(area->x1, bounds->x1);
    area->y1 = LV_MAX(area->y1, bounds->y1);
    area->x2 = LV_MIN(area->x2, bounds->x2);
    area->y2 = LV_MIN(area->y2, bounds->y2);
    return area->x1 <= area->x2 && area->y1 <= area->y2;
}

bool verse_table_view_cell_area(lv_obj_t *table, uint32_t row, uint32_t column,
                                lv_area_t *area)
{
    if (row >= lv_table_get_row_count(table) ||
        column >= lv_table_get_column_count(table)) {
        return false;
    }
    lv_area_t bounds;
    lv_obj_get_coords(table, &bounds);
    int32_t x = bounds.x1 - lv_obj_get_scroll_x(table);
    int32_t y = bounds.y1 - lv_obj_get_scroll_y(table);
    for (uint32_t index = 0; index < column; ++index) {
        x += lv_table_get_column_width(table, index);
    }
    for (uint32_t index = 0; index < row; ++index) {
        y += row_height(table, index);
    }
    lv_area_t visible = {x, y, x + lv_table_get_column_width(table, column) - 1,
                         y + row_height(table, row) - 1};
    if (!clip_area(&visible, &bounds)) {
        return false;
    }
    *area = visible;
    return true;
}

static void draw_surface(lv_event_t *event)
{
    lv_obj_t *table = lv_event_get_current_target(event);
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_area_t bounds;
    lv_obj_get_coords(table, &bounds);
    lv_draw_rect_dsc_t style;
    lv_draw_rect_dsc_init(&style);
    style.radius = TABLE_RADIUS;
    if (lv_event_get_code(event) == LV_EVENT_DRAW_POST) {
        style.bg_opa = LV_OPA_TRANSP;
        style.border_opa = LV_OPA_COVER;
        style.border_width = 1;
        style.border_color = lv_obj_get_style_border_color(table, LV_PART_ITEMS);
        lv_draw_rect(layer, &style, &bounds);
        return;
    }
    /* Clip each fill to its region, but round both against the outer box. */
    lv_area_t clip = layer->_clip_area;
    lv_area_t top = bounds;
    lv_area_t body = bounds;
    body.y1 += row_height(table, 0) - lv_obj_get_scroll_y(table);
    top.y2 = body.y1 - 1;
    if (clip_area(&top, &clip)) {
        layer->_clip_area = top;
        style.bg_opa = LV_OPA_COVER;
        style.bg_color = lv_obj_get_style_bg_color(table, LV_PART_ITEMS);
        lv_draw_rect(layer, &style, &bounds);
    }
    if (clip_area(&body, &clip)) {
        layer->_clip_area = body;
        style.bg_opa = LV_OPA_COVER;
        style.bg_color = lv_obj_get_style_bg_color(table, LV_PART_MAIN);
        lv_draw_rect(layer, &style, &bounds);
    }
    layer->_clip_area = clip;
}

static void draw_cell(lv_event_t *event)
{
    lv_draw_task_t *task = lv_event_get_draw_task(event);
    const lv_draw_dsc_base_t *base = lv_draw_task_get_draw_dsc(task);
    lv_obj_t *table = lv_event_get_current_target(event);
    if (base->part != LV_PART_ITEMS) {
        return;
    }
    lv_draw_border_dsc_t *border = lv_draw_task_get_border_dsc(task);
    if (border) {
        /* Each interior edge is one pixel. The outer stroke is separate. */
        border->side = (base->id1 ? LV_BORDER_SIDE_TOP : LV_BORDER_SIDE_NONE) |
                       (base->id2 ? LV_BORDER_SIDE_LEFT : LV_BORDER_SIDE_NONE);
        return;
    }
    lv_draw_label_dsc_t *label = lv_draw_task_get_label_dsc(task);
    if (label) {
        const VerseFonts *fonts = lv_event_get_user_data(event);
        if (base->id1 == 0) {
            label->font = fonts->bold;
        }
        if (lv_table_has_cell_ctrl(table, base->id1, base->id2,
                                   LV_TABLE_CELL_CTRL_CUSTOM_1)) {
            label->align = LV_TEXT_ALIGN_CENTER;
        } else if (lv_table_has_cell_ctrl(table, base->id1, base->id2,
                                          LV_TABLE_CELL_CTRL_CUSTOM_2)) {
            label->align = LV_TEXT_ALIGN_RIGHT;
        } else {
            label->align = LV_TEXT_ALIGN_LEFT;
        }
    }
}

static void style_table(lv_obj_t *table, const VerseTheme *theme,
                        const VerseFonts *fonts)
{
    lv_obj_remove_style_all(table);
    lv_obj_set_style_max_width(table, LV_PCT(100), LV_PART_MAIN);
    lv_obj_set_style_base_dir(table, LV_BASE_DIR_LTR, LV_PART_MAIN);
    lv_obj_set_style_radius(table, TABLE_RADIUS, LV_PART_MAIN);
    lv_obj_set_scroll_dir(table, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(table, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_elastic(table, false);
    lv_obj_set_scroll_momentum(table, false);
    lv_color_t ink = lv_color_hex(theme->ink);
    lv_color_t paper = lv_color_hex(theme->paper);
    lv_color_t grid = lv_color_hex(theme->strong);
    bool dark = lv_color_brightness(paper) < lv_color_brightness(ink);
    lv_color_t header = dark ? lv_color_mix(lv_color_hex(theme->raised), paper, 89)
                             : lv_color_mix(grid, paper, 56);
    lv_obj_set_style_bg_color(table, paper, LV_PART_MAIN);
    lv_obj_set_style_bg_color(table, header, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(table, LV_OPA_TRANSP, LV_PART_ITEMS);
    lv_obj_set_style_border_color(table, grid, LV_PART_ITEMS);
    lv_obj_set_style_border_opa(table, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_border_width(table, 1, LV_PART_ITEMS);
    lv_obj_set_style_border_side(table, LV_BORDER_SIDE_FULL, LV_PART_ITEMS);
    lv_obj_set_style_pad_hor(table, 13, LV_PART_ITEMS);
    lv_obj_set_style_pad_ver(table, 9, LV_PART_ITEMS);
    lv_obj_set_style_min_height(table, TABLE_ROW_HEIGHT, LV_PART_ITEMS);
    lv_obj_set_style_text_font(table, fonts->body, LV_PART_ITEMS);
    lv_obj_set_style_text_color(table, ink, LV_PART_ITEMS);
    lv_obj_set_send_draw_task_events(table, true);
    lv_obj_add_event_cb(table, draw_surface, LV_EVENT_DRAW_MAIN_BEGIN, NULL);
    lv_obj_add_event_cb(table, draw_surface, LV_EVENT_DRAW_POST, NULL);
    lv_obj_add_event_cb(table, draw_cell, LV_EVENT_DRAW_TASK_ADDED, (void *)fonts);
}

static void copy_visible(AetherMarkdownTableSpan span, char *output)
{
    for (const char *p = span.first; p < span.last; ++p) {
        if (*p == '\\' && p + 1 < span.last &&
            (p[1] == '|' || p[1] == '\\')) {
            ++p;
        }
        *output++ = *p;
    }
    *output = '\0';
}

static void set_cells(lv_obj_t *table, const char *first,
                      const AetherMarkdownTableBlock *block)
{
    char text[AETHER_MARKDOWN_BYTES];
    uint32_t row = 0;
    for (const char *line = first; line < block->after;) {
        const char *lf = memchr(line, '\n', (size_t)(block->after - line));
        const char *last = lf ? lf : block->after;
        AetherMarkdownTableSpan cells[AETHER_MARKDOWN_TABLE_COLUMNS];
        (void)aether_markdown_table_row(line, (size_t)(last - line), cells);
        for (uint32_t col = 0; col < block->columns; ++col) {
            copy_visible(cells[col], text);
            lv_table_set_cell_value(table, row, col, text);
            if (block->alignment[col] == AETHER_MARKDOWN_TABLE_CENTER) {
                lv_table_set_cell_ctrl(table, row, col,
                                       LV_TABLE_CELL_CTRL_CUSTOM_1);
            } else if (block->alignment[col] == AETHER_MARKDOWN_TABLE_RIGHT) {
                lv_table_set_cell_ctrl(table, row, col,
                                       LV_TABLE_CELL_CTRL_CUSTOM_2);
            }
        }
        ++row;
        line = lf ? lf + 1 : block->after;
        if (row == 1) {
            lf = memchr(line, '\n', (size_t)(block->after - line));
            line = lf ? lf + 1 : block->after;
        }
    }
}

void verse_table_view_add(lv_obj_t *document, const char *source,
                          const char *first,
                          const AetherMarkdownTableBlock *block,
                          const VerseTheme *theme, const VerseFonts *fonts)
{
    if (block->rows > AETHER_MARKDOWN_TABLE_ROWS ||
        block->rows * block->columns > TABLE_CELL_LIMIT) {
        lv_obj_t *notice = lv_label_create(document);
        if (notice) {
            lv_obj_set_style_text_font(notice, fonts->body, LV_PART_MAIN);
            lv_label_set_text(notice, "表格过大，请切换到源码查看");
        }
        return;
    }
    lv_obj_t *table = lv_table_create(document);
    if (!table) {
        return;
    }
    style_table(table, theme, fonts);
    lv_table_set_column_count(table, (uint32_t)block->columns);
    lv_table_set_row_count(table, (uint32_t)block->rows);
    for (uint32_t col = 0; col < block->columns; ++col) {
        lv_table_set_column_width(table, col, TABLE_COLUMN_WIDTH);
    }
    set_cells(table, first, block);
    lv_obj_set_width(table, (int32_t)block->columns * TABLE_COLUMN_WIDTH);
    /* LVGL reports its last content coordinate, not its pixel count. */
    lv_obj_set_height(table, lv_obj_get_self_height(table) + 1);
    int32_t offset = 0;
    for (const char *p = source; p < first; ++p) {
        offset += ((unsigned char)*p & 0xc0) != 0x80;
    }
    lv_obj_set_user_data(table, (void *)(intptr_t)offset);
}
