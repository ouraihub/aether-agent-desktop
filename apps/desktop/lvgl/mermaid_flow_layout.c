#include "mermaid_flow.h"

#include <string.h>

#define PAD 22
#define TITLE 24
#define RANK_GAP 76
#define ROW_GAP 40

typedef struct FlowLevel {
    int id[FLOW_ITEMS], rank[FLOW_ITEMS];
    uint32_t reach[FLOW_ITEMS];
    int count;
} FlowLevel;

static int child_at(const FlowGraph *graph, int node, int parent)
{
    while (node != FLOW_NONE && graph->items[node].parent != parent) {
        node = graph->items[node].parent;
    }
    return node;
}

static int slot(const FlowLevel *level, int id)
{
    for (int i = 0; i < level->count; ++i) {
        if (level->id[i] == id) return i;
    }
    return -1;
}

static void ranks(const FlowGraph *graph, FlowLevel *level, int parent)
{
    int from[FLOW_EDGES], to[FLOW_EDGES];
    for (int e = 0; e < graph->edge_count; ++e) {
        from[e] = slot(level, child_at(graph, graph->edges[e].from, parent));
        to[e] = slot(level, child_at(graph, graph->edges[e].to, parent));
        if (from[e] >= 0 && to[e] >= 0) {
            level->reach[from[e]] |= UINT32_C(1) << to[e];
        }
    }
    for (int k = 0; k < level->count; ++k) {
        for (int v = 0; v < level->count; ++v) {
            if (level->reach[v] & (UINT32_C(1) << k)) {
                level->reach[v] |= level->reach[k];
            }
        }
    }
    for (int pass = 0; pass < level->count; ++pass) {
        bool changed = false;
        for (int e = 0; e < graph->edge_count; ++e) {
            int a = from[e], b = to[e];
            if (a < 0 || b < 0 || (level->reach[b] & (UINT32_C(1) << a))) {
                continue;
            }
            if (level->rank[b] <= level->rank[a]) {
                level->rank[b] = level->rank[a] + 1;
                changed = true;
            }
        }
        if (!changed) break;
    }
}

static int maximum(int a, int b)
{
    return a > b ? a : b;
}

static void measure(FlowGraph *graph, int parent, FlowDirection direction,
                    int *width, int *height)
{
    FlowLevel level = {0};
    for (int i = 0; i < graph->count; ++i) {
        FlowItem *item = &graph->items[i];
        if (item->parent != parent) continue;
        if (item->shape == FLOW_GROUP) {
            measure(graph, i, item->direction, &item->w, &item->h);
        } else {
            item->w = item->shape == FLOW_DIAMOND ? 148 : 132;
            item->h = item->shape == FLOW_DIAMOND ? 76 : 56;
        }
        level.id[level.count++] = i;
    }
    ranks(graph, &level, parent);
    bool horizontal = direction == FLOW_LEFT || direction == FLOW_RIGHT;
    bool reverse = direction == FLOW_LEFT || direction == FLOW_UP;
    int main[FLOW_ITEMS] = {0}, cross[FLOW_ITEMS] = {0};
    int largest = 0;
    for (int i = 0; i < level.count; ++i) {
        const FlowItem *item = &graph->items[level.id[i]];
        int rank = level.rank[i];
        main[rank] = maximum(main[rank], horizontal ? item->w : item->h);
        cross[rank] += (horizontal ? item->h : item->w) + ROW_GAP;
        largest = maximum(largest, rank);
    }
    int extent = 0, breadth = 0;
    for (int rank = 0; rank <= largest; ++rank) {
        extent += main[rank] + (rank ? RANK_GAP : 0);
        breadth = maximum(breadth, cross[rank] ? cross[rank] - ROW_GAP : 0);
    }
    int offset = 0;
    for (int rank = 0; rank <= largest; ++rank) {
        int lane = cross[rank] ? (breadth - cross[rank] + ROW_GAP) / 2 : 0;
        for (int i = 0; i < level.count; ++i) {
            if (level.rank[i] != rank) continue;
            FlowItem *item = &graph->items[level.id[i]];
            int size = horizontal ? item->w : item->h;
            int along = offset + (main[rank] - size) / 2;
            if (reverse) along = extent - along - size;
            item->x = PAD + (horizontal ? along : lane);
            item->y = PAD + (horizontal ? lane : along);
            if (parent != FLOW_NONE) item->y += TITLE;
            lane += (horizontal ? item->h : item->w) + ROW_GAP;
        }
        offset += main[rank] + RANK_GAP;
    }
    *width = maximum(horizontal ? extent : breadth, 96) + 2 * PAD;
    *height = maximum(horizontal ? breadth : extent, 26) + 2 * PAD;
    if (parent != FLOW_NONE) *height += TITLE;
}

static void place(FlowGraph *graph, int parent, int x, int y)
{
    for (int i = 0; i < graph->count; ++i) {
        FlowItem *item = &graph->items[i];
        if (item->parent != parent) continue;
        item->x += x;
        item->y += y;
        if (item->shape == FLOW_GROUP) place(graph, i, item->x, item->y);
    }
}

bool verse_flow_layout(FlowGraph *graph, int *width, int *height)
{
    measure(graph, FLOW_NONE, graph->direction, width, height);
    if (*width > 4095 || *height > 4095 ||
        (int64_t)*width * *height > 3000000) return false;
    place(graph, FLOW_NONE, 0, 0);
    return true;
}
