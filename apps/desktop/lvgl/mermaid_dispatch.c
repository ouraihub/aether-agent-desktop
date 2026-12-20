#include "mermaid_theme.h"

#include <string.h>

typedef bool (*MermaidRenderer)(lv_obj_t *, const char *, const char *,
                               const VerseTheme *, const VerseFonts *);

static bool space(char value)
{
    return value == ' ' || value == '\t' || value == '\r';
}

static const char *diagram_start(const char *first, const char *after)
{
    while (first < after) {
        const char *newline = memchr(first, '\n', (size_t)(after - first));
        const char *end = newline ? newline : after;
        while (first < end && space(*first)) ++first;
        if (first < end && !(end - first >= 2 && first[0] == '%' &&
            first[1] == '%' && (end - first == 2 || first[2] != '{'))) {
            break;
        }
        first = newline ? newline + 1 : after;
    }
    return first;
}

static MermaidRenderer renderer_for(const char *first, const char *after)
{
    static const struct { const char *header; MermaidRenderer render; } routes[] = {
        {"flowchart", verse_mermaid_flowchart}, {"graph", verse_mermaid_flowchart},
        {"sequenceDiagram", verse_mermaid_sequence},
        {"classDiagram", verse_mermaid_class},
        {"stateDiagram", verse_mermaid_state}, {"stateDiagram-v2", verse_mermaid_state},
        {"erDiagram", verse_mermaid_er}, {"gantt", verse_mermaid_gantt},
        {"journey", verse_mermaid_journey}, {"mindmap", verse_mermaid_mindmap},
        {"timeline", verse_mermaid_timeline}, {"quadrantChart", verse_mermaid_quadrant},
        {"gitGraph", verse_mermaid_gitgraph}, {"pie", verse_mermaid_pie},
    };
    const char *end = first;
    while (end < after && !space(*end) && *end != '\n') ++end;
    size_t length = (size_t)(end - first);
    for (size_t i = 0; i < sizeof(routes) / sizeof(*routes); ++i) {
        if (strlen(routes[i].header) == length &&
            memcmp(first, routes[i].header, length) == 0) return routes[i].render;
    }
    return NULL;
}

bool verse_mermaid_render(lv_obj_t *parent, const char *first,
                          const char *after, const VerseTheme *theme,
                          const VerseFonts *fonts)
{
    if (!parent || !first || !after || after < first || !theme || !fonts ||
        (size_t)(after - first) > 16384U) return false;
    first = diagram_start(first, after);
    VerseTheme local = *theme;
    bool configured;
    if (!verse_mermaid_theme(&first, after, &local, &configured)) return false;
    first = diagram_start(first, after);
    MermaidRenderer render = renderer_for(first, after);
    if (!render) return false;
    lv_obj_t *viewport = lv_obj_create(parent);
    if (!viewport) return false;
    lv_obj_remove_style_all(viewport);
    lv_obj_set_size(viewport, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_clickable(viewport, false);
    lv_obj_set_scrollable(viewport, true);
    lv_obj_set_scroll_dir(viewport, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(viewport, LV_SCROLLBAR_MODE_AUTO);
    if (configured) {
        lv_obj_set_style_bg_color(viewport, lv_color_hex(local.paper), 0);
        lv_obj_set_style_bg_opa(viewport, LV_OPA_COVER, 0);
    }
    if (!render(viewport, first, after, &local, fonts)) {
        lv_obj_delete(viewport);
        return false;
    }
    return true;
}
