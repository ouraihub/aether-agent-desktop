#ifndef AETHER_VERSE_MERMAID_FLOW_H
#define AETHER_VERSE_MERMAID_FLOW_H

#include "mermaid.h"

#define FLOW_ITEMS 32
#define FLOW_EDGES 64
#define FLOW_STYLES 16
#define FLOW_NONE (-1)

typedef enum FlowDirection {
    FLOW_DOWN, FLOW_UP, FLOW_RIGHT, FLOW_LEFT
} FlowDirection;

typedef enum FlowShape {
    FLOW_BOX, FLOW_ROUND, FLOW_DIAMOND, FLOW_GROUP
} FlowShape;

typedef struct FlowPaint {
    uint32_t fill, stroke, ink;
    unsigned mask;
    unsigned weight;
} FlowPaint;

enum {FLOW_FILL = 1, FLOW_STROKE = 2, FLOW_INK = 4, FLOW_WEIGHT = 8};

typedef struct FlowItem {
    char id[48], label[128];
    FlowShape shape;
    FlowDirection direction;
    int parent, style;
    FlowPaint paint;
    int x, y, w, h;
} FlowItem;

typedef struct FlowEdge {
    int from, to;
    char label[128];
    bool arrow, dashed;
    FlowPaint paint;
} FlowEdge;

typedef struct FlowClass {
    char name[48];
    FlowPaint paint;
    bool defined;
} FlowClass;

typedef struct FlowGraph {
    FlowItem items[FLOW_ITEMS];
    FlowEdge edges[FLOW_EDGES];
    FlowClass classes[FLOW_STYLES];
    int count, edge_count, class_count;
    FlowDirection direction;
    FlowPaint links;
} FlowGraph;

bool verse_flow_parse(FlowGraph *graph, const char *first, const char *after);
bool verse_flow_layout(FlowGraph *graph, int *width, int *height);
bool verse_flow_style(FlowGraph *graph, char *line, bool *handled);
bool verse_flow_class(FlowGraph *graph, FlowItem *item, const char *name);
int verse_flow_item(FlowGraph *graph, const char *id, int parent, bool create);

#endif
