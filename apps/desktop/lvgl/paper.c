#include "shell.h"
#include "paper.h"
#include <stdlib.h>

/* Layout, mouse hit tests and IME all use the same insertion stops, relative
 * to the document (not the viewport). A terminal stop represents the LF. */
static VerseApp *owner(lv_obj_t *group)
{
    return lv_obj_get_user_data(lv_obj_get_screen(group));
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
    *line = (PaperLine){group, map->used, map->used, map->scalar[text + length - map->source]};
    lv_obj_set_user_data(group, line);
}

/* The Markdown parser supplies actual slices, not strings to search for.
 * Repeated words and hidden markup thus have distinct source positions. */
bool paper_span(lv_obj_t *group, const char *text, uint32_t length,
                const lv_font_t *font, uint32_t color, bool strike, bool code)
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
                                              font, strike, code};
    }
    line->end = map->used;
    return true;
}

static void measure(PaperMap *map, PaperLine *line)
{
    lv_obj_t *group = line->group;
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
    if (line->first != line->end || lv_obj_has_class(group, &lv_spangroup_class)) {
        lv_obj_set_height(group, height + y);
    } else {
        map->stops[line->first].height = 10;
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
    if (!app->document || app->editor || !app->map->used || !app->tab) {
        return false;
    }
    Note *note = &app->tab->note;
    int i = paper_index(app->map, note->history[note->index].cursor);
    PaperStop *stop = &app->map->stops[i];
    lv_area_t doc;
    lv_obj_get_coords(app->document, &doc);
    int32_t x = doc.x1 + stop->x, y = doc.y1 + stop->y;
    lv_area_set(area, x, y, x + 1, y + stop->height - 1);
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
    Note *note = &app->tab->note;
    Revision *rev = &note->history[note->index];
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
        if (selected || stop->code) {
            lv_area_t box = {p.x, p.y, p.x + stop->width - 1, p.y + stop->height - 1};
            rect.bg_color = lv_color_hex(selected ? app->theme.accent : app->theme.inline_code);
            rect.bg_opa = selected ? LV_OPA_30 : LV_OPA_COVER;
            lv_draw_rect(layer, &rect, &box);
        }
        if (stop->letter) {
            label.font = stop->font;
            label.color = lv_color_hex(stop->color);
            label.decor = stop->strike ? LV_TEXT_DECOR_STRIKETHROUGH : LV_TEXT_DECOR_NONE;
            lv_draw_character(layer, &label, &p, stop->letter);
        }
    }
    lv_area_t caret;
    if (start == end && !app->menu && paper_caret(app, &caret)) {
        rect.bg_color = lv_color_hex(app->theme.accent);
        rect.bg_opa = LV_OPA_COVER;
        lv_draw_rect(layer, &rect, &caret);
    }
}

void paper_attach(VerseApp *app)
{
    lv_obj_add_event_cb(app->document, paint, LV_EVENT_DRAW_POST, app);
}

void paper_render(VerseApp *app)
{
    PaperMap *map = app->map;
    map->used = map->count = 0;
    map->source = note_text(&app->tab->note);
    int32_t scalar = 0;
    for (int i = 0;; ++i) {
        map->scalar[i] = scalar;
        if (!map->source[i]) {
            break;
        }
        scalar += (map->source[i] & 0xc0) != 0x80;
    }
    verse_markdown_render(app->document, map->source, &app->theme, &app->store.fonts);
    map->source = NULL;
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
    Revision *rev = &app->tab->note.history[app->tab->note.index];
    if (map->used && rev->cursor == rev->anchor) {
        int idx = paper_index(map, rev->cursor);
        rev->cursor = map->stops[idx].pos;
        rev->anchor = rev->cursor;
    }
    if (!app->refresh) {
        paper_reveal(app);
    }
    lv_obj_invalidate(app->document);
}
