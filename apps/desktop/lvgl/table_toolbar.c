#include "shell.h"
#include "icons.h"
#include "table_view.h"

typedef struct TableTool {
    Command action;
    const char *icon;
    const char *label;
    bool divider;
} TableTool;

static const TableTool tools[] = {
    {TABLE_ALIGN_LEFT, "align-left", NULL, false},
    {TABLE_ALIGN_CENTER, "align-center", NULL, false},
    {TABLE_ALIGN_RIGHT, "align-right", NULL, false},
    {TABLE_ROW_ABOVE, "row-above", NULL, true},
    {TABLE_ROW_BELOW, "row-below", NULL, false},
    {TABLE_COLUMN_BEFORE, "column-before", NULL, false},
    {TABLE_COLUMN_AFTER, "column-after", NULL, false},
    {TABLE_TRANSPOSE, "transpose", NULL, false},
    {TABLE_DELETE_ROW, NULL, "删除行", true},
    {TABLE_DELETE_COLUMN, NULL, "删除列", false},
    {TABLE_DELETE, "trash", NULL, false},
};

lv_obj_t *table_control_at(const VerseApp *app, int32_t position)
{
    for (uint32_t i = lv_obj_get_child_count(app->document); i > 0; --i) {
        lv_obj_t *child = lv_obj_get_child(app->document, (int32_t)i - 1);
        if (lv_obj_check_type(child, &lv_table_class) &&
            (int32_t)(intptr_t)lv_obj_get_user_data(child) <= position) {
            return child;
        }
    }
    return NULL;
}

/* Column movement remains in the table menu; the floating strip shows the
 * reference's eleven controls without hiding the last three on narrow views. */
#define TOOL_INSET 4
#define TOOL_GAP 2
#define TOOL_HEIGHT 38
#define TOOL_WIDTH (2 * TOOL_INSET + 9 * 29 + 2 * 54 + 12 * TOOL_GAP + 2)

static bool enabled(lv_obj_t *table, Command action)
{
    uint32_t rows = lv_table_get_row_count(table);
    uint32_t columns = lv_table_get_column_count(table);
    switch (action) {
        case TABLE_DELETE_ROW: return rows > 1;
        case TABLE_DELETE_COLUMN: return columns > 1;
        case TABLE_TRANSPOSE:
            return rows <= AETHER_MARKDOWN_TABLE_COLUMNS && (rows > 1 || columns > 1);
        case TABLE_ROW_ABOVE:
        case TABLE_ROW_BELOW: return rows < AETHER_MARKDOWN_TABLE_ROWS;
        case TABLE_COLUMN_BEFORE:
        case TABLE_COLUMN_AFTER: return columns < AETHER_MARKDOWN_TABLE_COLUMNS;
        default: return true;
    }
}

static Command alignment(lv_obj_t *table, const AetherMarkdownTableCell *cell)
{
    uint32_t row = cell->row > 1 ? (uint32_t)(cell->row - 1) : 0;
    uint32_t col = (uint32_t)cell->column;
    if (lv_table_has_cell_ctrl(table, row, col, LV_TABLE_CELL_CTRL_CUSTOM_1)) {
        return TABLE_ALIGN_CENTER;
    }
    if (lv_table_has_cell_ctrl(table, row, col, LV_TABLE_CELL_CTRL_CUSTOM_2)) {
        return TABLE_ALIGN_RIGHT;
    }
    return TABLE_ALIGN_LEFT;
}

static void populate(VerseApp *app, lv_obj_t *table, Command selected,
                     int32_t panel_width)
{
    int32_t x = TOOL_INSET;
    int32_t chrome = TOOL_WIDTH - (9 * 29 + 2 * 54);
    int32_t controls = panel_width - chrome;
    int32_t nominal = 0;
    for (size_t i = 0; i < sizeof(tools) / sizeof(tools[0]); ++i) {
        const TableTool *tool = &tools[i];
        if (tool->divider) {
            lv_obj_t *line = shell_panel(app->table_toolbar, 1, 16);
            lv_obj_set_pos(line, x, 11);
            shell_fill(line, app->theme.strong, 0);
            x += 1 + TOOL_GAP;
        }
        int32_t start = MulDiv(nominal, controls, TOOL_WIDTH - chrome);
        nominal += tool->label ? 54 : 29;
        int32_t width = MulDiv(nominal, controls, TOOL_WIDTH - chrome) - start;
        lv_obj_t *button = shell_button(app->table_toolbar, tool->action,
                                        width, 28);
        lv_obj_set_click_focusable(button, false);
        lv_obj_set_pos(button, x, 5);
        static const char *const tips[] = {
            [TABLE_ALIGN_LEFT] = "列左对齐", [TABLE_ALIGN_CENTER] = "列居中对齐",
            [TABLE_ALIGN_RIGHT] = "列右对齐", [TABLE_ROW_ABOVE] = "上方插入行",
            [TABLE_ROW_BELOW] = "下方插入行", [TABLE_COLUMN_BEFORE] = "左侧插入列",
            [TABLE_COLUMN_AFTER] = "右侧插入列", [TABLE_TRANSPOSE] = "行列转置",
            [TABLE_DELETE_ROW] = "删除行", [TABLE_DELETE_COLUMN] = "删除列",
            [TABLE_DELETE] = "删除表格"
        };
        shell_tooltip(button, tool->action < sizeof(tips) / sizeof(tips[0]) &&
                              tips[tool->action] ? tips[tool->action] : "表格操作");
        bool active = tool->action == selected;
        bool available = enabled(table, tool->action);
        lv_obj_set_disabled(button, active || !available);
        if (active) {
            shell_fill(button, app->theme.accent_soft, 6);
        }
        uint32_t color = active ? app->theme.accent :
                         available ? app->theme.soft : app->theme.muted;
        if (tool->icon) {
            (void)verse_icon(button, tool->icon, color);
        } else {
            shell_label(button, tool->label, app->store.fonts.ui, color);
        }
        x += width + TOOL_GAP;
    }
}

void table_toolbar_update(VerseApp *app)
{
    if (app->table_toolbar) {
        lv_obj_delete(app->table_toolbar);
        app->table_toolbar = NULL;
    }
    if (!app->table_tools_open || !app->document || !app->tab ||
        app->read_only || app->editor || app->menu || app->dialog_overlay) {
        return;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    AetherMarkdownTableCell cell;
    if (!verse_application_table_cell(&app->application,
                                      note->history[note->index].cursor,
                                      &cell) || cell.row == 1) {
        app->table_tools_open = false;
        return;
    }
    lv_obj_t *table = table_control_at(app, cell.first);
    if (!table) {
        return;
    }
    lv_area_t bounds, view;
    lv_obj_get_coords(table, &bounds);
    lv_obj_get_coords(app->paper, &view);
    if (bounds.y2 < view.y1 || bounds.y1 > view.y2) {
        return;
    }
    int32_t width = LV_MIN(TOOL_WIDTH, lv_area_get_width(&view) - 2 * TOOL_INSET);
    if (width < 250 || lv_area_get_height(&view) < TOOL_HEIGHT + 2 * TOOL_INSET) {
        return;
    }
    int32_t x = LV_CLAMP(view.x1 + TOOL_INSET, bounds.x1,
                         view.x2 + 1 - width - TOOL_INSET);
    int32_t above = bounds.y1 - TOOL_HEIGHT - 8;
    int32_t below = bounds.y2 + 9;
    int32_t top = view.y1 + TOOL_INSET;
    int32_t bottom = view.y2 + 1 - TOOL_INSET;
    int32_t y = above >= top ? above : below + TOOL_HEIGHT <= bottom ? below : top;
    app->table_toolbar = shell_panel(app->screen, width, TOOL_HEIGHT);
    lv_obj_set_clickable(app->table_toolbar, true);
    lv_obj_set_pos(app->table_toolbar, x, y);
    shell_fill(app->table_toolbar, app->theme.raised, 11);
    shell_lift(app->table_toolbar, &app->theme, 14);
    lv_obj_set_style_border_color(app->table_toolbar,
                                  lv_color_hex(app->theme.strong), 0);
    lv_obj_set_style_shadow_offset_y(app->table_toolbar, 4, 0);
    lv_obj_set_style_clip_corner(app->table_toolbar, true, 0);
    populate(app, table, alignment(table, &cell), width);
}
