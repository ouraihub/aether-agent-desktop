#include "mermaid_flow.h"

#include <string.h>

static char *space(char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
    return p;
}

static bool id_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

static bool copy(char *out, size_t size, const char *first, const char *last)
{
    size_t n = (size_t)(last - first);
    if (n == 0 || n >= size) return false;
    memcpy(out, first, n);
    out[n] = '\0';
    return true;
}

int verse_flow_item(FlowGraph *graph, const char *id, int parent, bool create)
{
    for (int i = 0; i < graph->count; ++i) {
        if (strcmp(graph->items[i].id, id) == 0) return i;
    }
    if (!create || graph->count == FLOW_ITEMS) return -1;
    int index = graph->count;
    FlowItem *item = &graph->items[index];
    if (!copy(item->id, sizeof(item->id), id, id + strlen(id))) return -1;
    memcpy(item->label, item->id, strlen(id) + 1);
    item->parent = parent;
    item->style = FLOW_NONE;
    item->direction = graph->direction;
    ++graph->count;
    return index;
}

static bool direction(const char *word, FlowDirection *out)
{
    if (strcmp(word, "LR") == 0) *out = FLOW_RIGHT;
    else if (strcmp(word, "RL") == 0) *out = FLOW_LEFT;
    else if (strcmp(word, "TB") == 0 || strcmp(word, "TD") == 0) *out = FLOW_DOWN;
    else if (strcmp(word, "BT") == 0) *out = FLOW_UP;
    else return false;
    return true;
}

static bool label(char **cursor, const char *closing, char *out, size_t size)
{
    char *p = *cursor;
    char *first = p;
    char *last;
    if (*p == '"') {
        first = p + 1;
        last = strchr(first, '"');
        if (!last) return false;
        p = last + 1;
    } else {
        p = strstr(first, closing);
        if (!p) return false;
        last = p;
    }
    size_t n = strlen(closing);
    if (strncmp(p, closing, n) != 0) return false;
    *cursor = p + n;
    return copy(out, size, first, last);
}

static int endpoint(FlowGraph *graph, char **cursor, int parent)
{
    char id[48];
    char *p = space(*cursor);
    char *first = p;
    while (id_char(*p)) ++p;
    if (!copy(id, sizeof(id), first, p)) return -1;
    int index = verse_flow_item(graph, id, parent, true);
    if (index < 0) return -1;
    FlowItem *item = &graph->items[index];
    p = space(p);
    if (*p == '[' || *p == '(' || *p == '{') {
        if (item->shape == FLOW_GROUP) return -1;
        char open = *p++;
        const char *closing = open == '[' ? "]" : open == '(' ? ")" : "}";
        item->shape = open == '[' ? FLOW_BOX : open == '(' ? FLOW_ROUND : FLOW_DIAMOND;
        if (open == '(' && *p == '(') {
            ++p;
            closing = "))";
        }
        if (!label(&p, closing, item->label, sizeof(item->label))) return -1;
        if (item->parent == FLOW_NONE && parent != FLOW_NONE) item->parent = parent;
    }
    if (strncmp(p, ":::", 3) == 0) {
        char name[48];
        first = p += 3;
        while (id_char(*p)) ++p;
        if (!copy(name, sizeof(name), first, p) ||
            !verse_flow_class(graph, item, name)) return -1;
    }
    *cursor = space(p);
    return index;
}

static bool statement(FlowGraph *graph, char *line, int parent)
{
    bool handled;
    if (!verse_flow_style(graph, line, &handled)) return false;
    if (handled) return true;
    int from = endpoint(graph, &line, parent);
    if (from < 0) return false;
    while (*line) {
        if (graph->edge_count == FLOW_EDGES) return false;
        FlowEdge *edge = &graph->edges[graph->edge_count];
        if (strncmp(line, "-.->", 4) == 0) {
            edge->arrow = true;
            edge->dashed = true;
            line += 4;
        } else if (strncmp(line, "-->", 3) == 0) {
            edge->arrow = true;
            line += 3;
        } else if (strncmp(line, "---", 3) == 0) {
            line += 3;
        } else {
            return false;
        }
        line = space(line);
        if (*line == '|') {
            ++line;
            if (!label(&line, "|", edge->label, sizeof(edge->label))) return false;
        }
        int to = endpoint(graph, &line, parent);
        if (to < 0) return false;
        edge->from = from;
        edge->to = to;
        from = to;
        ++graph->edge_count;
    }
    return true;
}

static int group(FlowGraph *graph, char *text, int parent)
{
    char id[48];
    char *p = text;
    while (id_char(*p)) ++p;
    if (!copy(id, sizeof(id), text, p)) return -1;
    int old = verse_flow_item(graph, id, parent, false);
    int item = verse_flow_item(graph, id, parent, true);
    if (item < 0 || item == parent) return -1;
    FlowItem *node = &graph->items[item];
    if (old >= 0 && (node->shape == FLOW_GROUP || node->parent != FLOW_NONE))
        return -1;
    node->parent = parent;
    node->shape = FLOW_GROUP;
    node->direction = parent == FLOW_NONE ? graph->direction :
                      graph->items[parent].direction;
    p = space(p);
    if (*p == '[') {
        ++p;
        if (!label(&p, "]", node->label, sizeof(node->label)) || *space(p))
            return -1;
    } else if (*p && !copy(node->label, sizeof(node->label), text, text + strlen(text))) {
        return -1;
    }
    return item;
}

static bool body_line(FlowGraph *graph, char *line, int *parent, unsigned *depth)
{
    if (strncmp(line, "subgraph ", 9) == 0) {
        if (*depth == 6) return false;
        int index = group(graph, space(line + 9), *parent);
        if (index < 0) return false;
        *parent = index;
        ++*depth;
        return true;
    }
    if (strcmp(line, "end") == 0) {
        if (*parent == FLOW_NONE) return false;
        *parent = graph->items[*parent].parent;
        --*depth;
        return true;
    }
    if (strncmp(line, "direction ", 10) == 0) {
        return *parent != FLOW_NONE &&
               direction(space(line + 10), &graph->items[*parent].direction);
    }
    return statement(graph, line, *parent);
}

bool verse_flow_parse(FlowGraph *graph, const char *first, const char *after)
{
    bool header = false;
    int parent = FLOW_NONE;
    unsigned depth = 0;
    for (const char *p = first; p < after;) {
        const char *next = memchr(p, '\n', (size_t)(after - p));
        const char *last = next ? next : after;
        while (last > p && (last[-1] == '\r' || last[-1] == ' ' || last[-1] == '\t'))
            --last;
        char storage[512];
        size_t length = (size_t)(last - p);
        if (length >= sizeof(storage)) return false;
        memcpy(storage, p, length);
        storage[length] = '\0';
        p = next ? next + 1 : after;
        char *line = space(storage);
        if (!*line || strncmp(line, "%%", 2) == 0 || strncmp(line, "//", 2) == 0)
            continue;
        if (!header) {
            char *arg = strpbrk(line, " \t");
            if (arg) *arg++ = '\0';
            if (strcmp(line, "flowchart") != 0 && strcmp(line, "graph") != 0)
                return false;
            if (arg && !direction(space(arg), &graph->direction)) return false;
            header = true;
        } else if (!body_line(graph, line, &parent, &depth)) {
            return false;
        }
    }
    if (!header || depth || !graph->count) return false;
    for (int i = 0; i < graph->class_count; ++i) {
        if (!graph->classes[i].defined) return false;
    }
    return true;
}
