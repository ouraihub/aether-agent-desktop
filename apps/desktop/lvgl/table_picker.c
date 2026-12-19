#include "shell.h"

#include <stdio.h>

#define GRID_ROWS 8
#define GRID_COLUMNS 10

typedef struct TablePicker {
    VerseApp *app;
    Tab *tab;
    uint64_t revision;
    int32_t first, last;
    unsigned rows, columns;
    bool updating;
    lv_obj_t *fields[2];
    lv_obj_t *grid[GRID_ROWS][GRID_COLUMNS];
    lv_obj_t *error;
} TablePicker;

static void preview(TablePicker *picker)
{
    const VerseTheme *theme = &picker->app->theme;
    lv_color_t paper = lv_color_hex(theme->paper);
    lv_color_t accent = lv_color_hex(theme->accent);
    for (unsigned r = 0; r < GRID_ROWS; ++r) {
        for (unsigned c = 0; c < GRID_COLUMNS; ++c) {
            lv_obj_t *cell = picker->grid[r][c];
            bool active = r < picker->rows && c < picker->columns;
            lv_obj_set_style_bg_color(cell, active ?
                lv_color_mix(accent, paper, r ? 38 : 117) : paper, 0);
            lv_obj_set_style_border_color(cell, active ?
                lv_color_mix(accent, paper, 154) : lv_color_hex(theme->line), 0);
        }
    }
}

static void choose(TablePicker *picker, unsigned rows, unsigned columns)
{
    picker->rows = rows;
    picker->columns = columns;
    picker->updating = true;
    char number[4];
    int size = snprintf(number, sizeof(number), "%u", rows);
    if (size > 0 && (size_t)size < sizeof(number)) {
        lv_textarea_set_text(picker->fields[0], number);
    }
    size = snprintf(number, sizeof(number), "%u", columns);
    if (size > 0 && (size_t)size < sizeof(number)) {
        lv_textarea_set_text(picker->fields[1], number);
    }
    picker->updating = false;
    preview(picker);
}

static void insert(TablePicker *picker)
{
    VerseApp *app = picker->app;
    if (app->tab != picker->tab || app->read_only ||
        app->tab->note->change != picker->revision) {
        lv_label_set_text(picker->error, "文档已变化，请重新打开此窗口");
        return;
    }
    int32_t next;
    if (!verse_application_insert_table(&app->application, picker->first,
            picker->last, picker->rows, picker->columns, &next)) {
        lv_label_set_text(picker->error, "无法在此处插入表格，请检查位置和长度");
        return;
    }
    app->tab->selected_from = app->tab->selected_to = (uint32_t)next;
    close_toolbar_dialog(app);
    app->reveal = true;
    app->refresh = true;
}

static void grid_event(lv_event_t *event)
{
    TablePicker *picker = lv_event_get_user_data(event);
    lv_obj_t *cell = lv_event_get_current_target(event);
    unsigned index = (unsigned)(uintptr_t)lv_obj_get_user_data(cell);
    choose(picker, index / GRID_COLUMNS + 1, index % GRID_COLUMNS + 1);
    if (lv_event_get_code(event) == LV_EVENT_DOUBLE_CLICKED) {
        insert(picker);
    }
}

static void action_event(lv_event_t *event)
{
    TablePicker *picker = lv_event_get_user_data(event);
    uintptr_t action = (uintptr_t)lv_obj_get_user_data(
        lv_event_get_current_target(event));
    if (action == 0) {
        close_toolbar_dialog(picker->app);
    } else if (action == 1) {
        insert(picker);
    } else {
        unsigned *value = action < 4 ? &picker->rows : &picker->columns;
        if ((action & 1) && *value > 1) {
            --*value;
        } else if (!(action & 1) && *value < AETHER_MARKDOWN_TABLE_SIZE) {
            ++*value;
        }
        choose(picker, picker->rows, picker->columns);
    }
}

static void number_event(lv_event_t *event)
{
    TablePicker *picker = lv_event_get_user_data(event);
    if (picker->updating) {
        return;
    }
    if (lv_event_get_code(event) == LV_EVENT_READY) {
        insert(picker);
        return;
    }
    lv_obj_t *field = lv_event_get_current_target(event);
    unsigned *value = field == picker->fields[0] ? &picker->rows :
        &picker->columns;
    const char *text = lv_textarea_get_text(field);
    if (*text) {
        unsigned number = 0;
        for (; *text; ++text) {
            number = number * 10 + (unsigned)(*text - '0');
        }
        *value = LV_CLAMP(1, number, AETHER_MARKDOWN_TABLE_SIZE);
        if (number != *value) {
            choose(picker, picker->rows, picker->columns);
        } else {
            preview(picker);
        }
    }
}

static lv_obj_t *button(TablePicker *picker, lv_obj_t *parent,
                        const char *name, uintptr_t action,
                        int x, int y, int width, int height)
{
    VerseApp *app = picker->app;
    lv_obj_t *control = shell_button(parent, NONE, width, height);
    lv_obj_set_pos(control, x, y);
    lv_obj_set_user_data(control, (void *)action);
    lv_obj_add_event_cb(control, action_event, LV_EVENT_CLICKED, picker);
    if (action == 1) {
        shell_fill(control, app->theme.accent, 9);
        shell_lift(control, &app->theme, 9);
    }
    shell_label(control, name, app->store.fonts.ui,
                action == 1 ? app->theme.accent_ink : app->theme.soft);
    return control;
}

static void dimension(TablePicker *picker, lv_obj_t *box, unsigned axis, int x)
{
    VerseApp *app = picker->app;
    lv_obj_t *label = shell_label(box, axis ? "列" : "行",
                                 app->store.fonts.ui, app->theme.soft);
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, x, 276);
    lv_obj_t *field = lv_textarea_create(box);
    picker->fields[axis] = field;
    lv_obj_set_pos(field, x + 21, 268);
    lv_obj_set_size(field, 74, 30);
    lv_textarea_set_one_line(field, true);
    lv_textarea_set_accepted_chars_static(field, "0123456789");
    lv_textarea_set_max_length(field, 2);
    lv_obj_set_style_radius(field, 9, 0);
    lv_obj_set_style_pad_all(field, 4, 0);
    lv_obj_set_style_pad_right(field, 22, 0);
    lv_obj_set_style_text_align(field, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_font(field, app->store.fonts.caption, 0);
    lv_obj_set_style_text_color(field, lv_color_hex(app->theme.ink), 0);
    lv_obj_set_style_bg_color(field, lv_color_hex(app->theme.paper), 0);
    lv_obj_set_style_border_width(field, 1, 0);
    lv_obj_set_style_border_color(field, lv_color_hex(app->theme.line), 0);
    lv_obj_set_style_border_color(field, lv_color_hex(app->theme.accent),
                                  LV_STATE_FOCUSED);
    lv_obj_add_event_cb(field, number_event, LV_EVENT_VALUE_CHANGED, picker);
    lv_obj_add_event_cb(field, number_event, LV_EVENT_READY, picker);
    button(picker, box, "⌃", 2 + 2 * axis, x + 74, 269, 19, 14);
    button(picker, box, "⌄", 3 + 2 * axis, x + 74, 283, 19, 14);
}

static void release_picker(lv_event_t *event)
{
    lv_free(lv_event_get_user_data(event));
}

void open_table_picker(VerseApp *app)
{
    TablePicker *picker = lv_malloc_zeroed(sizeof(*picker));
    if (!picker) {
        if (app->status) {
            lv_label_set_text(app->status, "内存不足，无法打开表格选择器");
        }
        return;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    const AetherMarkdownRevision *revision = &note->history[note->index];
    picker->app = app;
    picker->tab = app->tab;
    picker->revision = note->change;
    picker->first = LV_MIN(revision->anchor, revision->cursor);
    picker->last = LV_MAX(revision->anchor, revision->cursor);
    lv_obj_t *box = toolbar_dialog_box(app, 380, 320);
    if (!lv_obj_add_event_cb(box, release_picker, LV_EVENT_DELETE, picker)) {
        lv_free(picker);
        close_toolbar_dialog(app);
        return;
    }
    lv_obj_add_event_cb(app->dialog_overlay, action_event, LV_EVENT_CLICKED,
                        picker);
    lv_obj_set_style_bg_opa(app->dialog_overlay, LV_OPA_30, 0);
    shell_fill(box, app->theme.raised, 16);
    lv_obj_set_clickable(box, true);
    lv_obj_t *title = shell_label(box, "插入表格", app->store.fonts.bold,
                                 app->theme.ink);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 19, 19);
    button(picker, box, "×", 0, 337, 14, 31, 28);
    for (unsigned r = 0; r < GRID_ROWS; ++r) {
        for (unsigned c = 0; c < GRID_COLUMNS; ++c) {
            lv_obj_t *cell = shell_button(box, NONE, 28, 20);
            picker->grid[r][c] = cell;
            lv_obj_set_pos(cell, 32 + (int32_t)c * 32, 62 + (int32_t)r * 24);
            shell_fill(cell, app->theme.paper, 4);
            lv_obj_set_style_border_width(cell, 1, 0);
            lv_obj_set_user_data(cell, (void *)(uintptr_t)(r * GRID_COLUMNS + c));
            lv_obj_add_event_cb(cell, grid_event, LV_EVENT_HOVER_OVER, picker);
            lv_obj_add_event_cb(cell, grid_event, LV_EVENT_CLICKED, picker);
            lv_obj_add_event_cb(cell, grid_event, LV_EVENT_DOUBLE_CLICKED, picker);
        }
    }
    dimension(picker, box, 0, 19);
    dimension(picker, box, 1, 125);
    button(picker, box, "插入", 1, 306, 268, 54, 30);
    picker->error = shell_label(box, "", app->store.fonts.caption,
                                app->theme.seal);
    lv_obj_align(picker->error, LV_ALIGN_TOP_LEFT, 19, 300);
    choose(picker, 3, 3);
    if (!toolbar_dialog_focus(app, picker->fields, 2)) {
        close_toolbar_dialog(app);
    }
}
