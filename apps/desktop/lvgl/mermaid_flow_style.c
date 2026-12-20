#include "mermaid_flow.h"
#include "mermaid_theme.h"

#include <string.h>

static char *trim(char *text)
{
    while (*text == ' ' || *text == '\t') ++text;
    char *end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t')) *--end = 0;
    return text;
}

static bool stroke_width(const char *text, unsigned *width)
{
    if (text[0] < '1' || text[0] > '8') return false;
    if (text[1] != '\0' && strcmp(text + 1, "px") != 0) return false;
    *width = (unsigned)(text[0] - '0');
    return true;
}

static bool properties(char *line, FlowPaint *paint, unsigned allowed)
{
    if (!*line) return false;
    for (char *part = line; part;) {
        char *next = strchr(part, ',');
        if (next) *next++ = '\0';
        char *value = strchr(part, ':');
        if (!value) return false;
        *value++ = '\0';
        char *key = trim(part);
        value = trim(value);
        uint32_t *out = NULL;
        unsigned flag;
        if (strcmp(key, "stroke-width") == 0) {
            flag = FLOW_WEIGHT;
            if (!stroke_width(value, &paint->weight)) return false;
        } else {
            if (strcmp(key, "fill") == 0) {
                flag = FLOW_FILL;
                out = &paint->fill;
            } else if (strcmp(key, "stroke") == 0) {
                flag = FLOW_STROKE;
                out = &paint->stroke;
            } else if (strcmp(key, "color") == 0) {
                flag = FLOW_INK;
                out = &paint->ink;
            } else {
                return false;
            }
            if (!verse_mermaid_color(value, value + strlen(value), out))
                return false;
        }
        if (!(allowed & flag)) return false;
        paint->mask |= flag;
        part = next;
    }
    return true;
}

static int style_class(FlowGraph *graph, const char *name)
{
    size_t length = strlen(name);
    if (length == 0 || length >= sizeof(graph->classes[0].name)) return -1;
    for (int i = 0; i < graph->class_count; ++i) {
        if (strcmp(graph->classes[i].name, name) == 0) return i;
    }
    if (graph->class_count == FLOW_STYLES) return -1;
    int index = graph->class_count++;
    memcpy(graph->classes[index].name, name, length + 1);
    return index;
}

bool verse_flow_class(FlowGraph *graph, FlowItem *item, const char *name)
{
    int index = style_class(graph, name);
    if (index < 0) return false;
    item->style = index;
    return true;
}

static bool style_links(FlowGraph *graph, char *name, char *values)
{
    const unsigned allowed = FLOW_STROKE | FLOW_INK | FLOW_WEIGHT;
    if (strcmp(name, "default") == 0)
        return properties(values, &graph->links, allowed);
    for (char *part = name; part;) {
        char *next = strchr(part, ',');
        if (next) *next++ = '\0';
        unsigned index = 0;
        if (!*part) return false;
        for (const char *p = part; *p; ++p) {
            if (*p < '0' || *p > '9' || index >= FLOW_EDGES) return false;
            index = index * 10 + (unsigned)(*p - '0');
        }
        if (index >= (unsigned)graph->edge_count) return false;
        char copy[512];
        size_t length = strlen(values);
        if (length >= sizeof(copy)) return false;
        memcpy(copy, values, length + 1);
        if (!properties(copy, &graph->edges[index].paint, allowed)) return false;
        part = next;
    }
    return true;
}

bool verse_flow_style(FlowGraph *graph, char *line, bool *handled)
{
    const unsigned all = FLOW_FILL | FLOW_STROKE | FLOW_INK | FLOW_WEIGHT;
    static const char *const commands[] = {"classDef", "class", "style", "linkStyle"};
    char *subject = NULL;
    size_t cmd;
    for (cmd = 0; cmd < sizeof(commands) / sizeof(*commands); ++cmd) {
        size_t n = strlen(commands[cmd]);
        if (strncmp(line, commands[cmd], n) == 0 &&
            (line[n] == ' ' || line[n] == '\t')) {
            subject = trim(line + n);
            break;
        }
    }
    *handled = subject != NULL;
    if (!subject) return true;
    char *values = strpbrk(subject, " \t");
    if (!values) return false;
    *values++ = '\0';
    values = trim(values);
    if (cmd == 0) {
        int index = style_class(graph, subject);
        if (index < 0 || !properties(values, &graph->classes[index].paint, all))
            return false;
        graph->classes[index].defined = true;
        return true;
    }
    if (cmd == 3) return style_links(graph, subject, values);
    if (cmd == 1) {
        for (char *id = subject; id;) {
            char *next = strchr(id, ',');
            if (next) *next++ = '\0';
            int index = verse_flow_item(graph, id, FLOW_NONE, false);
            if (index < 0 || !verse_flow_class(graph, &graph->items[index], values))
                return false;
            id = next;
        }
        return true;
    }
    int index = verse_flow_item(graph, subject, FLOW_NONE, false);
    return index >= 0 && properties(values, &graph->items[index].paint, all);
}
