#include "mermaid_mindmap.h"
#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define MM_SOURCE 4096u
#define MM_NODES 48u
#define MM_LABEL 80u
#define MM_DEPTH 8u
#define MM_NODE_W 126
#define MM_NODE_H 42
#define MM_X_GAP 46
#define MM_Y_GAP 24
#define MM_PAD 20
#define MM_SVG_CAP 16384u

typedef struct MindNode {
    char label[MM_LABEL];
    unsigned depth;
    unsigned indent;
    unsigned parent;
    unsigned row;
    char shape;
} MindNode;

typedef struct SvgBuffer {
    char data[MM_SVG_CAP];
    size_t used;
} SvgBuffer;

static bool append(SvgBuffer *svg, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int count = vsnprintf(svg->data + svg->used,
                          sizeof(svg->data) - svg->used, format, args);
    va_end(args);
    if (count < 0 || (size_t)count >= sizeof(svg->data) - svg->used) {
        return false;
    }
    svg->used += (size_t)count;
    return true;
}


static bool starts(const char *p, const char *end, const char *text)
{
    size_t n = strlen(text);
    return (size_t)(end - p) >= n && memcmp(p, text, n) == 0;
}

static bool parse_node(const char *p, const char *end, MindNode *node)
{
    const char *label = p;
    const char *open = NULL;
    const char *close = NULL;
    char shape = 'r';
    for (const char *q = p; q < end; ++q) {
        if (*q == '[' || *q == '(' || *q == '{' ||
            (*q == ')' && q + 1 < end && q[1] == ')')) {
            open = q;
            break;
        }
    }
    if (open != NULL) {
        if (starts(open, end, "((")) {
            shape = 'c'; label = open + 2;
            if (end - open < 4 || end[-2] != ')' || end[-1] != ')') return false;
            close = end - 2;
        } else if (starts(open, end, "))")) {
            shape = 'b'; label = open + 2;
            if (end - open < 4 || end[-2] != '(' || end[-1] != '(') return false;
            close = end - 2;
        } else if (*open == '[') {
            shape = 's'; label = open + 1;
            if (end[-1] != ']') return false;
            close = end - 1;
        } else if (*open == '(') {
            shape = 'r'; label = open + 1;
            if (end[-1] != ')') return false;
            close = end - 1;
        } else if (starts(open, end, "{{")) {
            shape = 'h'; label = open + 2;
            if (end - open < 4 || end[-2] != '}' || end[-1] != '}') return false;
            close = end - 2;
        } else return false;
        if (close < label) return false;
        end = close;
    } else {
        label = p;
    }
    while (label < end && (*label == ' ' || *label == '\t')) ++label;
    while (end > label && (end[-1] == ' ' || end[-1] == '\t')) --end;
    size_t length = (size_t)(end - label);
    if (!length || length >= sizeof(node->label)) return false;
    memcpy(node->label, label, length);
    node->label[length] = '\0';
    node->shape = shape;
    return true;
}


bool verse_mermaid_mindmap(lv_obj_t *parent, const char *first,
                           const char *after, const VerseTheme *theme,
                           const VerseFonts *fonts)
{
    if (!parent || !first || !after || after < first || !theme || !fonts ||
        (size_t)(after - first) > MM_SOURCE) return false;
    MindNode nodes[MM_NODES] = {{0}};
    unsigned count = 0, max_depth = 0, max_row = 0;
    unsigned stack[MM_DEPTH + 1] = {0};
    unsigned previous_indent = 0, depth = 0;
    bool header = false;
    for (const char *line = first; line < after;) {
        const char *next = memchr(line, '\n', (size_t)(after - line));
        const char *end = next ? next : after;
        if (end > line && end[-1] == '\r') --end;
        const char *p = line;
        unsigned indent = 0;
        while (p < end && (*p == ' ' || *p == '\t')) {
            indent += *p == '\t' ? 4u : 1u;
            ++p;
        }
        while (end > p && (end[-1] == ' ' || end[-1] == '\t')) --end;
        if (p < end) {
            if (!header) {
                if ((size_t)(end - p) != 7 || memcmp(p, "mindmap", 7)) return false;
                header = true;
            } else {
                if (count >= MM_NODES) return false;
                if (count == 0) {
                    depth = 0;
                } else if (indent > previous_indent) {
                    if (depth >= MM_DEPTH) return false;
                    ++depth;
                } else if (indent < previous_indent) {
                    while (depth && indent < nodes[stack[depth]].indent) --depth;
                    if (indent != nodes[stack[depth]].indent) return false;
                } else if (indent != previous_indent) {
                    return false;
                }
                MindNode *node = &nodes[count];
                if (!parse_node(p, end, node)) return false;
                node->depth = depth;
                node->indent = indent;
                node->parent = depth ? stack[depth - 1] : 0;
                node->row = count;
                stack[depth] = count;
                previous_indent = indent;
                if (depth > max_depth) max_depth = depth;
                max_row = count++;
            }
        }
        line = next ? next + 1 : after;
    }
    if (!header || !count) return false;
    int width = (int)(max_depth + 1u) * (MM_NODE_W + MM_X_GAP) - MM_X_GAP + 2 * MM_PAD;
    int height = (int)(max_row + 1u) * (MM_NODE_H + MM_Y_GAP) - MM_Y_GAP + 2 * MM_PAD;
    if (width > 1800 || height > 2600) return false;
    SvgBuffer svg = {{0}, 0};
    if (!append(&svg,
                "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" "
                "viewBox=\"0 0 %d %d\"><g fill=\"none\" stroke=\"#%06x\" stroke-width=\"2\">",
                width, height, width, height, theme->line & 0xffffffu)) return false;
    for (unsigned i = 1; i < count; ++i) {
        const MindNode *node = &nodes[i];
        const MindNode *up = &nodes[node->parent];
        int x1 = MM_PAD + (int)up->depth * (MM_NODE_W + MM_X_GAP) + MM_NODE_W;
        int y1 = MM_PAD + (int)up->row * (MM_NODE_H + MM_Y_GAP) + MM_NODE_H / 2;
        int x2 = MM_PAD + (int)node->depth * (MM_NODE_W + MM_X_GAP);
        int y2 = MM_PAD + (int)node->row * (MM_NODE_H + MM_Y_GAP) + MM_NODE_H / 2;
        int mid = x1 + (x2 - x1) / 2;
        if (!append(&svg, "<path d=\"M%d %d H%d V%d H%d\"/>", x1, y1, mid, y2, x2)) return false;
    }
    if (!append(&svg, "</g><g fill=\"#%06x\" stroke=\"#%06x\" stroke-width=\"2\">",
                theme->raised & 0xffffffu, theme->accent & 0xffffffu)) return false;
    for (unsigned i = 0; i < count; ++i) {
        const MindNode *node = &nodes[i];
        int x = MM_PAD + (int)node->depth * (MM_NODE_W + MM_X_GAP);
        int y = MM_PAD + (int)node->row * (MM_NODE_H + MM_Y_GAP);
        bool ok;
        if (node->shape == 'c') {
            ok = append(&svg,
                        "<ellipse cx=\"%d\" cy=\"%d\" rx=\"%d\" ry=\"%d\"/>",
                        x + MM_NODE_W / 2, y + MM_NODE_H / 2,
                        MM_NODE_W / 2, MM_NODE_H / 2);
        } else if (node->shape == 'h') {
            ok = append(&svg,
                        "<polygon points=\"%d,%d %d,%d %d,%d %d,%d %d,%d %d,%d\"/>",
                        x + 14, y, x + MM_NODE_W - 14, y,
                        x + MM_NODE_W, y + MM_NODE_H / 2,
                        x + MM_NODE_W - 14, y + MM_NODE_H,
                        x + 14, y + MM_NODE_H, x, y + MM_NODE_H / 2);
        } else {
            ok = append(&svg,
                        "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\"/>",
                        x, y, MM_NODE_W, MM_NODE_H,
                        node->shape == 's' ? 0 : (node->shape == 'b' ? 18 : 8));
        }
        if (!ok) return false;
    }
    if (!append(&svg, "</g></svg>")) return false;
    lv_obj_t *canvas = verse_mermaid_canvas(parent, width, height);
    if (!canvas) return false;
    if (!verse_mermaid_svg_render(canvas, svg.data, (uint32_t)width, (uint32_t)height)) {
        lv_obj_delete(canvas);
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        const MindNode *node = &nodes[i];
        int x = MM_PAD + (int)node->depth * (MM_NODE_W + MM_X_GAP);
        int y = MM_PAD + (int)node->row * (MM_NODE_H + MM_Y_GAP);
        verse_mermaid_label(canvas, node->label, x + 5, y + 3, MM_NODE_W - 10,
                            fonts->body, theme->ink, LV_TEXT_ALIGN_CENTER);
    }
    return true;
}
