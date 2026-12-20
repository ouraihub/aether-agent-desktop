#include "mermaid_flow.h"
#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SVG_CAPACITY 32768

typedef struct SvgBuffer { char data[SVG_CAPACITY]; size_t used; } SvgBuffer;
typedef struct Point { int x, y; } Point;
typedef struct Route { Point point[5], label; int count, dx, dy; } Route;

static bool append(SvgBuffer *svg, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vsnprintf(svg->data + svg->used,
                      sizeof(svg->data) - svg->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof(svg->data) - svg->used) return false;
    svg->used += (size_t)n;
    return true;
}

static void apply_paint(FlowPaint *target, const FlowPaint *source)
{
    if (source->mask & FLOW_FILL) target->fill = source->fill;
    if (source->mask & FLOW_STROKE) target->stroke = source->stroke;
    if (source->mask & FLOW_INK) target->ink = source->ink;
    if (source->mask & FLOW_WEIGHT) target->weight = source->weight;
}

static FlowPaint node_paint(const FlowGraph *graph, const FlowItem *item,
                            const VerseTheme *theme)
{
    FlowPaint paint = {theme->raised, theme->accent, theme->ink, 0, 2};
    if (item->shape == FLOW_GROUP) paint.fill = theme->paper;
    for (int i = 0; i < graph->class_count; ++i) {
        const FlowClass *style = &graph->classes[i];
        if (i == item->style) continue;
        if (strcmp(style->name, "default") == 0) apply_paint(&paint, &style->paint);
    }
    if (item->style >= 0) apply_paint(&paint, &graph->classes[item->style].paint);
    apply_paint(&paint, &item->paint);
    return paint;
}

static FlowPaint edge_paint(const FlowGraph *graph, const FlowEdge *edge,
                            const VerseTheme *theme)
{
    FlowPaint paint = {0, theme->muted, theme->ink, 0, 2};
    apply_paint(&paint, &graph->links);
    apply_paint(&paint, &edge->paint);
    return paint;
}

static Route route_for(const FlowItem *a, const FlowItem *b)
{
    int ax = a->x + a->w / 2, ay = a->y + a->h / 2;
    int bx = b->x + b->w / 2, by = b->y + b->h / 2;
    Route route = {0};
    if (a == b) {
        int right = a->x + a->w;
        route.point[0] = (Point){right, ay};
        route.point[1] = (Point){right + 16, ay};
        route.point[2] = (Point){right + 16, a->y - 14};
        route.point[3] = (Point){ax, a->y - 14};
        route.point[4] = (Point){ax, a->y};
        route.count = 5;
        route.dy = 1;
        route.label = (Point){ax, a->y - 29};
        return route;
    }
    route.count = 4;
    if (abs(bx - ax) >= abs(by - ay)) {
        bool right = bx >= ax;
        ax = right ? a->x + a->w : a->x;
        bx = right ? b->x : b->x + b->w;
        int middle = (ax + bx) / 2;
        route.point[1] = (Point){middle, ay};
        route.point[2] = (Point){middle, by};
        route.dx = right ? 1 : -1;
        route.label = (Point){middle, (ay + by) / 2 - 22};
    } else {
        bool down = by >= ay;
        ay = down ? a->y + a->h : a->y;
        by = down ? b->y : b->y + b->h;
        int middle = (ay + by) / 2;
        route.point[1] = (Point){ax, middle};
        route.point[2] = (Point){bx, middle};
        route.dy = down ? 1 : -1;
        route.label = (Point){(ax + bx) / 2 + 42, middle - 22};
    }
    route.point[0] = (Point){ax, ay};
    route.point[3] = (Point){bx, by};
    return route;
}

static bool connector(SvgBuffer *svg, const FlowGraph *graph,
                      const FlowEdge *edge, const VerseTheme *theme)
{
    Route route = route_for(&graph->items[edge->from], &graph->items[edge->to]);
    FlowPaint paint = edge_paint(graph, edge, theme);
    unsigned stroke = (unsigned)(paint.stroke & 0xffffffU);
    if (!append(svg, "<polyline fill=\"none\" stroke=\"#%06x\" stroke-width=\"%u\"%s "
                "points=\"", stroke, paint.weight,
                edge->dashed ? " stroke-dasharray=\"5 4\"" : "")) return false;
    for (int i = 0; i < route.count; ++i) {
        if (!append(svg, "%d,%d ", route.point[i].x, route.point[i].y)) return false;
    }
    if (!append(svg, "\"/>")) return false;
    if (edge->arrow) {
        Point tip = route.point[route.count - 1];
        int tail_x = tip.x - 8 * route.dx;
        int tail_y = tip.y - 8 * route.dy;
        return append(svg, "<path fill=\"#%06x\" d=\"M%d %d L%d %d L%d %d Z\"/>",
            stroke, tip.x, tip.y, tail_x - 4 * route.dy, tail_y - 4 * route.dx,
            tail_x + 4 * route.dy, tail_y + 4 * route.dx);
    }
    return true;
}

static bool shape(SvgBuffer *svg, const FlowItem *item, FlowPaint paint)
{
    unsigned fill = (unsigned)(paint.fill & 0xffffffU);
    unsigned stroke = (unsigned)(paint.stroke & 0xffffffU);
    int x = item->x, y = item->y, w = item->w, h = item->h;
    if (item->shape == FLOW_DIAMOND) {
        return append(svg, "<polygon fill=\"#%06x\" stroke=\"#%06x\" "
            "stroke-width=\"%u\" points=\"%d,%d %d,%d %d,%d %d,%d\"/>",
            fill, stroke, paint.weight, x + w / 2, y, x + w, y + h / 2,
            x + w / 2, y + h, x, y + h / 2);
    }
    unsigned radius = item->shape == FLOW_ROUND ? (unsigned)h / 2U : 7U;
    return append(svg, "<rect fill=\"#%06x\" stroke=\"#%06x\" stroke-width=\"%u\" "
        "rx=\"%u\" x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\"/>",
        fill, stroke, paint.weight, radius, x, y, w, h);
}

static bool groups(SvgBuffer *svg, const FlowGraph *graph, int parent,
                   const VerseTheme *theme)
{
    for (int i = 0; i < graph->count; ++i) {
        const FlowItem *item = &graph->items[i];
        if (item->parent != parent || item->shape != FLOW_GROUP) continue;
        if (!shape(svg, item, node_paint(graph, item, theme)) ||
            !groups(svg, graph, i, theme)) return false;
    }
    return true;
}

static bool geometry(SvgBuffer *svg, const FlowGraph *graph,
                     const VerseTheme *theme, int width, int height)
{
    if (!append(svg, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" "
        "height=\"%d\" viewBox=\"0 0 %d %d\">", width, height, width, height) ||
        !groups(svg, graph, FLOW_NONE, theme)) return false;
    for (int i = 0; i < graph->edge_count; ++i) {
        if (!connector(svg, graph, &graph->edges[i], theme)) return false;
    }
    for (int i = 0; i < graph->count; ++i) {
        const FlowItem *item = &graph->items[i];
        if (item->shape != FLOW_GROUP &&
            !shape(svg, item, node_paint(graph, item, theme))) return false;
    }
    return append(svg, "</svg>");
}

static void labels(lv_obj_t *canvas, const FlowGraph *graph,
                   const VerseTheme *theme, const VerseFonts *fonts)
{
    for (int i = 0; i < graph->count; ++i) {
        const FlowItem *item = &graph->items[i];
        bool group = item->shape == FLOW_GROUP;
        int pad = item->shape == FLOW_DIAMOND ? 34 : 12;
        const lv_font_t *font = group ? fonts->caption : fonts->body;
        int y = item->y + 5;
        if (!group) {
            lv_point_t text;
            lv_text_get_size(&text, item->label, font, 0, 0,
                             item->w - 2 * pad, LV_TEXT_FLAG_NONE);
            if (text.y < item->h) y = item->y + (item->h - text.y) / 2;
        }
        verse_mermaid_label(canvas, item->label, item->x + pad, y,
            item->w - 2 * pad, font, node_paint(graph, item, theme).ink,
            group ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER);
    }
    for (int i = 0; i < graph->edge_count; ++i) {
        const FlowEdge *edge = &graph->edges[i];
        if (!edge->label[0]) continue;
        Route route = route_for(&graph->items[edge->from], &graph->items[edge->to]);
        verse_mermaid_label(canvas, edge->label, route.label.x - 48, route.label.y,
            96, fonts->caption, edge_paint(graph, edge, theme).ink, LV_TEXT_ALIGN_CENTER);
    }
}

bool verse_mermaid_flowchart(lv_obj_t *parent, const char *first,
                             const char *after, const VerseTheme *theme,
                             const VerseFonts *fonts)
{
    FlowGraph graph = {0};
    graph.direction = FLOW_DOWN;
    int width, height;
    if (!verse_flow_parse(&graph, first, after) ||
        !verse_flow_layout(&graph, &width, &height)) return false;
    SvgBuffer svg = {0};
    if (!geometry(&svg, &graph, theme, width, height)) return false;
    lv_obj_t *canvas = verse_mermaid_canvas(parent, width, height);
    if (!canvas) return false;
    if (!verse_mermaid_svg_render(canvas, svg.data, (uint32_t)width, (uint32_t)height)) {
        lv_obj_delete(canvas);
        return false;
    }
    labels(canvas, &graph, theme, fonts);
    return true;
}
