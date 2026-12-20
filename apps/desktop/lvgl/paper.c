#include "shell.h"
#include "paper.h"
#include "table_view.h"
#include <stdlib.h>

/* Layout, mouse hit tests and IME all use the same insertion stops, relative
 * to the document (not the viewport). A terminal stop represents the LF. */
static VerseApp *owner(lv_obj_t *group)
{
    return lv_obj_get_user_data(lv_obj_get_screen(group));
}

void paper_toggle_task(VerseApp *app, lv_obj_t *checkbox)
{
    if (!app || !app->tab || app->read_only || !checkbox) {
        return;
    }
    int32_t position = (int32_t)(intptr_t)lv_obj_get_user_data(checkbox);
    AetherMarkdownDocument *note = app->tab->note;
    const char *text = aether_markdown_document_text(note);
    int32_t length = aether_markdown_document_length(text);
    if (position < 0 || position >= length) {
        return;
    }
    char value[2] = {text[aether_markdown_document_offset(text, position)] == ' '
        ? 'x' : ' ', '\0'};
    if (aether_markdown_document_replace(note, position, position + 1, value)) {
        app->refresh = true;
    }
}

void paper_task_checkbox(lv_event_t *event)
{
    lv_obj_t *checkbox = lv_event_get_current_target(event);
    paper_toggle_task(owner(checkbox), checkbox);
}
static bool caret_enabled(const VerseApp *app)
{
    if (!app || !app->document || app->editor || app->read_only ||
        !app->tab || app->menu || app->dialog_overlay || app->transition) {
        return false;
    }
    if (GetForegroundWindow() != app->window && GetFocus() != app->window) {
        return false;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    const AetherMarkdownRevision *revision = &note->history[note->index];
    return revision->cursor == revision->anchor;
}

static void caret_blink(lv_timer_t *timer)
{
    VerseApp *app = lv_timer_get_user_data(timer);
    bool enabled = caret_enabled(app);
    if (!enabled) {
        if (app && app->caret_visible) {
            app->caret_visible = false;
            lv_obj_invalidate(app->document);
        }
        return;
    }
    app->caret_visible = !app->caret_visible;
    lv_obj_invalidate(app->document);
}

void paper_blink_start(VerseApp *app)
{
    paper_blink_stop(app);
    app->caret_visible = true;
    app->caret_timer = lv_timer_create(caret_blink, 530, app);
}

void paper_blink_stop(VerseApp *app)
{
    if (app->caret_timer) {
        lv_timer_delete(app->caret_timer);
        app->caret_timer = NULL;
    }
    app->caret_visible = true;
}

void paper_blink_reset(VerseApp *app)
{
    app->caret_visible = caret_enabled(app);
    if (app->caret_timer) {
        lv_timer_reset(app->caret_timer);
    }
    if (app->document) {
        lv_obj_invalidate(app->document);
    }
}

void paper_line(lv_obj_t *group, const char *text, uint32_t length)
{
    VerseApp *app = owner(group);
    if (app->editor) {
        return;
    }
    PaperMap *map = app->map;
    if (map->count) {
        ++map->used;
    }
    PaperLine *line = &map->lines[map->count++];
    int32_t limit = length == 0 ?
        aether_markdown_document_length(map->source) :
        map->scalar[text + length - map->source];
    *line = (PaperLine){group, map->used, map->used, limit};
    lv_obj_set_user_data(group, line);
}

/* The Markdown parser supplies actual slices, not strings to search for.
 * Repeated words and hidden markup thus have distinct source positions. */
bool paper_span(lv_obj_t *group, const char *text, uint32_t length,
                const lv_font_t *font, uint32_t color, lv_text_decor_t decor,
                uint32_t background, lv_opa_t background_opa)
{
    PaperLine *line = lv_obj_get_user_data(group);
    if (!line) {
        return false;
    }
    PaperMap *map = owner(group)->map;
    const unsigned char *p = (const unsigned char *)text;
    for (uint32_t i = 0; i < length;) {
        int32_t pos = map->scalar[text + i - map->source];
        uint32_t ch = p[i++];
        if (ch >= 128) {
            ch &= ch < 224 ? 31u : ch < 240 ? 15u : 7u;
            while (i < length && (p[i] & 0xc0) == 0x80) {
                ch = (ch << 6) | (p[i++] & 63u);
            }
        }
        int32_t width = lv_font_get_glyph_width(font, ch, 0);
        map->stops[map->used++] = (PaperStop){pos, 0, 0, width, 0, ch, color,
                                              font, decor, background, background_opa};
    }
    line->end = map->used;
    return true;
}

static void measure(PaperMap *map, PaperLine *line)
{
    lv_obj_t *group = line->group;
    /* Text spans are selection content, not LVGL controls. The Win32 paper
     * handler owns drag selection and must receive clicks on newly rendered
     * spans as well as clicks on the empty line. */
    lv_obj_set_clickable(group, false);
    lv_obj_set_click_focusable(group, false);
    int32_t width = lv_obj_get_content_width(group);
    const lv_font_t *font = lv_obj_get_style_text_font(group, 0);
    int32_t height = lv_font_get_line_height(font);
    int32_t spacing = lv_obj_get_style_text_line_space(group, 0);
    int32_t x = 0, y = 0;
    for (int j = line->first; j <= line->end; ++j) {
        PaperStop *stop = &map->stops[j];
        if (j == line->end) {
            *stop = (PaperStop){0};
            stop->pos = line->limit;
            stop->width = 3;
        } else if (x && x + stop->width > width) {
            x = 0;
            y += height + spacing;
        }
        stop->x = x;
        stop->y = y;
        stop->height = height;
        x += stop->width;
    }
    /* Only the custom text runs own their height. Gap and placeholder
     * containers provide an insertion stop without surrendering layout. */
    if (lv_obj_has_class(group, &lv_spangroup_class)) {
        lv_obj_set_height(group, height + y);
    }
}

int paper_index(const PaperMap *map, int32_t pos)
{
    int lo = 0, hi = map->used;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (map->stops[mid].pos < pos) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return LV_MIN(lo, map->used - 1);
}

int paper_nearest(const PaperMap *map, int32_t x, int32_t y)
{
    int best = -1;
    int32_t dy = INT32_MAX, dx = INT32_MAX;
    for (int i = 0; i < map->used; ++i) {
        const PaperStop *stop = &map->stops[i];
        int32_t row = abs(y - (stop->y + stop->height / 2));
        int32_t col = abs(x - stop->x);
        if (row < dy || (row == dy && col < dx)) {
            best = i;
            dy = row;
            dx = col;
        }
    }
    return best;
}

bool paper_caret(VerseApp *app, lv_area_t *area)
{
    if (!app->document || app->editor || !app->tab) {
        return false;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    int32_t cursor = note->history[note->index].cursor;
    AetherMarkdownTableCell cell;
    if (verse_application_table_cell(&app->application, cursor, &cell) &&
        cell.row != 1) {
        lv_obj_t *table = table_control_at(app, cell.first);
        uint32_t row = cell.row > 1 ? (uint32_t)(cell.row - 1) : 0;
        if (table && verse_table_view_cell_area(table, row,
                                                (uint32_t)cell.column, area)) {
            int32_t height = lv_font_get_line_height(app->store.fonts.body);
            int32_t inset = lv_obj_get_style_pad_left(table, LV_PART_ITEMS);
            int32_t x = LV_MIN(area->x1 + inset, area->x2);
            int32_t y = area->y1 + LV_MAX(0, (lv_area_get_height(area) - height) / 2);
            lv_area_set(area, x, y, x + 1, LV_MIN(area->y2, y + height - 1));
            return true;
        }
    }
    if (!app->map->used) {
        return false;
    }
    int i = paper_index(app->map, cursor);
    PaperStop *stop = &app->map->stops[i];
    lv_area_t doc;
    lv_obj_get_coords(app->document, &doc);
    int32_t x = doc.x1 + stop->x, y = doc.y1 + stop->y;
    int32_t width = LV_MAX(2, (int32_t)GetDpiForWindow(app->window) / 96);
    lv_area_set(area, x, y, x + width - 1, y + stop->height - 1);
    return true;
}

void paper_reveal(VerseApp *app)
{
    lv_area_t caret, view;
    if (!app->reveal || !paper_caret(app, &caret)) {
        return;
    }
    app->reveal = false;
    lv_obj_get_coords(app->paper, &view);
    int32_t d = caret.y1 < view.y1 ? view.y1 - caret.y1 + 6 :
                caret.y2 > view.y2 ? view.y2 - caret.y2 - 6 : 0;
    if (d) {
        lv_obj_scroll_by(app->paper, 0, d, LV_ANIM_OFF);
    }
}

static void paint(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    if (!app->tab || app->transition) {
        return;
    }
    AetherMarkdownDocument *note = app->tab->note;
    AetherMarkdownRevision *rev = &note->history[note->index];
    int32_t start = LV_MIN(rev->cursor, rev->anchor);
    int32_t end = LV_MAX(rev->cursor, rev->anchor);
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_area_t doc, view;
    lv_obj_get_coords(app->document, &doc);
    lv_obj_get_coords(app->paper, &view);
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init(&rect);
    for (int i = 0; i < app->map->used; ++i) {
        const PaperStop *stop = &app->map->stops[i];
        lv_point_t p = {stop->x + doc.x1, stop->y + doc.y1};
        if (p.y > view.y2 || p.y + stop->height < view.y1) {
            continue;
        }
        bool selected = start <= stop->pos && stop->pos < end;
        if (selected || stop->background_opa) {
            lv_area_t box = {p.x, p.y, p.x + stop->width - 1, p.y + stop->height - 1};
            rect.bg_color = lv_color_hex(selected ? app->theme.accent : stop->background);
            rect.bg_opa = selected ? LV_OPA_30 : stop->background_opa;
            lv_draw_rect(layer, &rect, &box);
        }
        if (stop->letter) {
            label.font = stop->font;
            label.color = lv_color_hex(stop->color);
            label.decor = stop->decor;
            lv_draw_character(layer, &label, &p, stop->letter);
        }
    }
    lv_area_t caret;
    if (start == end && caret_enabled(app) && app->caret_visible &&
        paper_caret(app, &caret)) {
        rect.bg_color = lv_color_hex(app->theme.accent);
        rect.bg_opa = LV_OPA_COVER;
        lv_draw_rect(layer, &rect, &caret);
    }
}

void paper_attach(VerseApp *app)
{
    lv_obj_add_event_cb(app->document, paint, LV_EVENT_DRAW_POST, app);
    paper_blink_start(app);
}

static void table_cell_selected(lv_event_t *event)
{
    lv_obj_t *table = lv_event_get_current_target(event);
    VerseApp *app = lv_event_get_user_data(event);
    if (!app->tab || app->editor || app->read_only) {
        return;
    }
    uint32_t row = 0;
    uint32_t column = 0;
    lv_table_get_selected_cell(table, &row, &column);
    int32_t start = (int32_t)(intptr_t)lv_obj_get_user_data(table);
    AetherMarkdownTableCell cell;
    if (!verse_application_table_cell_at(&app->application, start,
                                          row, column, &cell)) {
        return;
    }
    AetherMarkdownRevision *revision = &app->tab->note->history[
        app->tab->note->index];
    revision->anchor = revision->cursor = cell.first;
    bool double_click = app->table_click_pending &&
        app->table_click_cell == cell.first &&
        lv_tick_elaps(app->table_click_tick) <= GetDoubleClickTime();
    app->table_click_pending = !double_click;
    app->table_click_tick = lv_tick_get();
    app->table_click_cell = cell.first;
    if (double_click) {
        app->table_tools_open = true;
    }
    table_toolbar_update(app);
    lv_obj_invalidate(app->document);
}

void paper_render(VerseApp *app)
{
    PaperMap *map = app->map;
    map->used = map->count = 0;
    map->source = aether_markdown_document_text(app->tab->note);
    int32_t scalar = 0;
    for (int i = 0;; ++i) {
        map->scalar[i] = scalar;
        if (!map->source[i]) {
            break;
        }
        scalar += (map->source[i] & 0xc0) != 0x80;
    }
    const VerseInlineView view = {map->source, format_model(app),
                                  &app->theme, &app->store.fonts, app};

    verse_markdown_render(app->document, &view);
    map->source = NULL;
    for (uint32_t i = 0; i < lv_obj_get_child_count(app->document); ++i) {
        lv_obj_t *table = lv_obj_get_child(app->document, (int32_t)i);
        if (lv_obj_check_type(table, &lv_table_class)) {
            lv_obj_set_clickable(table, !app->editor && !app->read_only);
            lv_obj_add_event_cb(table, table_cell_selected,
                                LV_EVENT_VALUE_CHANGED, app);
        }
    }
    if (app->editor) {
        return;
    }
    if (map->count) {
        ++map->used;
    }
    lv_obj_update_layout(app->document);
    for (int i = 0; i < map->count; ++i) {
        measure(map, &map->lines[i]);
    }
    lv_obj_update_layout(app->document);
    lv_area_t doc;
    lv_obj_get_coords(app->document, &doc);
    for (int i = 0; i < map->count; ++i) {
        PaperLine *line = &map->lines[i];
        lv_area_t area;
        lv_obj_get_content_coords(line->group, &area);
        for (int j = line->first; j <= line->end; ++j) {
            map->stops[j].x += area.x1 - doc.x1;
            map->stops[j].y += area.y1 - doc.y1;
        }
    }
    AetherMarkdownRevision *rev = &app->tab->note->history[
        app->tab->note->index];
    AetherMarkdownTableCell cell;
    if (map->used && rev->cursor == rev->anchor &&
        !verse_application_table_cell(&app->application, rev->cursor, &cell)) {
        int idx = paper_index(map, rev->cursor);
        rev->cursor = map->stops[idx].pos;
        rev->anchor = rev->cursor;
    }
    if (!app->refresh) {
        paper_reveal(app);
    }
    lv_obj_invalidate(app->document);
    table_toolbar_update(app);
    paper_update_selection_ui(app);
}
