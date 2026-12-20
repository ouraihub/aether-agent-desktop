#include "mermaid_flow.h"
#include "mermaid_theme.h"

#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
        return 1; \
    } \
} while (0)

static int item_index(const FlowGraph *graph, const char *id)
{
    for (int i = 0; i < graph->count; ++i) {
        if (strcmp(graph->items[i].id, id) == 0) return i;
    }
    return -1;
}

static int flow_semantics(void)
{
    static const char source[] =
        "flowchart LR\n"
        "subgraph workers [Workers]\n"
        "direction TB\n"
        "start(Start):::hot -->|dispatch| choose{Choice}\n"
        "end\n"
        "choose --> finish(Finish)\n"
        "classDef hot fill:#ffeeaa,stroke:#123456,color:#000000,stroke-width:2px\n"
        "style finish fill:blue,stroke:red\n"
        "linkStyle 0 stroke:green,stroke-width:3px\n";
    FlowGraph graph = {0};
    CHECK(verse_flow_parse(&graph, source, source + strlen(source)));
    CHECK(graph.direction == FLOW_RIGHT);
    CHECK(graph.count == 4 && graph.edge_count == 2 && graph.class_count == 1);

    int workers = item_index(&graph, "workers");
    int start = item_index(&graph, "start");
    int choose = item_index(&graph, "choose");
    int finish = item_index(&graph, "finish");
    CHECK(workers >= 0 && start >= 0 && choose >= 0 && finish >= 0);
    CHECK(graph.items[workers].shape == FLOW_GROUP);
    CHECK(strcmp(graph.items[workers].label, "Workers") == 0);
    CHECK(graph.items[workers].parent == FLOW_NONE);
    CHECK(graph.items[workers].direction == FLOW_DOWN);
    CHECK(graph.items[start].parent == workers && graph.items[choose].parent == workers);
    CHECK(graph.items[start].shape == FLOW_ROUND);
    CHECK(strcmp(graph.items[start].label, "Start") == 0);
    CHECK(graph.items[choose].shape == FLOW_DIAMOND);
    CHECK(strcmp(graph.items[choose].label, "Choice") == 0);
    CHECK(graph.items[finish].parent == FLOW_NONE);
    CHECK(graph.items[finish].shape == FLOW_ROUND);
    CHECK(strcmp(graph.items[finish].label, "Finish") == 0);

    CHECK(graph.edges[0].from == start && graph.edges[0].to == choose);
    CHECK(graph.edges[0].arrow && !graph.edges[0].dashed);
    CHECK(strcmp(graph.edges[0].label, "dispatch") == 0);
    CHECK(graph.edges[1].from == choose && graph.edges[1].to == finish);

    int style = graph.items[start].style;
    CHECK(style == 0 && graph.classes[style].defined);
    CHECK(graph.classes[style].paint.mask ==
          (FLOW_FILL | FLOW_STROKE | FLOW_INK | FLOW_WEIGHT));
    CHECK(graph.classes[style].paint.fill == 0xffeeaa);
    CHECK(graph.classes[style].paint.stroke == 0x123456);
    CHECK(graph.classes[style].paint.ink == 0x000000);
    CHECK(graph.classes[style].paint.weight == 2);
    CHECK((graph.items[finish].paint.mask & (FLOW_FILL | FLOW_STROKE)) ==
          (FLOW_FILL | FLOW_STROKE));
    CHECK(graph.items[finish].paint.fill == 0x0000ff);
    CHECK(graph.items[finish].paint.stroke == 0xff0000);
    CHECK((graph.edges[0].paint.mask & (FLOW_STROKE | FLOW_WEIGHT)) ==
          (FLOW_STROKE | FLOW_WEIGHT));
    CHECK(graph.edges[0].paint.stroke == 0x008000);
    CHECK(graph.edges[0].paint.weight == 3);
    int width, height;
    CHECK(verse_flow_layout(&graph, &width, &height));
    const FlowItem *frame = &graph.items[workers];
    const FlowItem *a = &graph.items[start];
    const FlowItem *b = &graph.items[choose];
    const FlowItem *c = &graph.items[finish];
    CHECK(a->x > frame->x && b->x + b->w < frame->x + frame->w);
    CHECK(a->y + a->h < b->y && b->y + b->h < frame->y + frame->h);
    CHECK(c->x > frame->x + frame->w && c->x + c->w < width);
    CHECK(frame->y + frame->h < height);
    return 0;
}

static int theme_semantics(void)
{
    static const char source[] =
        "%%{init:{\"theme\":\"dark\",\"themeVariables\":{"
        "\"lineColor\":\"#123456\"}}}%%\n"
        "flowchart LR\n"
        "a --> b\n";
    VerseTheme theme = {0};
    const char *first = source;
    bool configured = false;
    CHECK(verse_mermaid_theme(&first, source + strlen(source), &theme,
                              &configured));
    CHECK(configured);
    CHECK(theme.paper == 0x202029 && theme.raised == 0x333341);
    CHECK(theme.ink == 0xf3f3fb && theme.line == 0x123456);
    FlowGraph graph = {0};
    CHECK(verse_flow_parse(&graph, first, source + strlen(source)));
    CHECK(graph.count == 2 && graph.edge_count == 1);
    static const char yaml[] =
        "---\nconfig:\n  themeVariables:\n    primaryTextColor: '#123'\n"
        "  theme: forest\n---\npie\n";
    first = yaml;
    CHECK(verse_mermaid_theme(&first, yaml + strlen(yaml), &theme, &configured));
    CHECK(configured && strcmp(first, "pie\n") == 0);
    CHECK(theme.ink == 0x112233 && theme.raised == 0xd4edc9);
    return 0;
}

static int colors(void)
{
    uint32_t color = 0;
    static const char short_hex[] = " #abc ";
    CHECK(verse_mermaid_color(short_hex,
                              short_hex + sizeof(short_hex) - 1, &color));
    CHECK(color == 0xaabbcc);
    static const char long_hex[] = "#A1B2C3";
    static const char green[] = "green";
    static const char short_bad[] = "#12";
    static const char rgb_bad[] = "rgb(1,2,3)";
    CHECK(verse_mermaid_color(long_hex, long_hex + sizeof(long_hex) - 1, &color));
    CHECK(color == 0xa1b2c3);
    CHECK(verse_mermaid_color(green, green + sizeof(green) - 1, &color));
    CHECK(color == 0x008000);
    color = 0xdeadbeef;
    CHECK(!verse_mermaid_color(short_bad,
                               short_bad + sizeof(short_bad) - 1, &color));
    CHECK(color == 0xdeadbeef);
    CHECK(!verse_mermaid_color(rgb_bad,
                               rgb_bad + sizeof(rgb_bad) - 1, &color));
    CHECK(color == 0xdeadbeef);
    return 0;
}

static int malformed(void)
{
    static const char bad_endpoint[] = "flowchart LR\na -->\n";
    static const char unclosed_group[] =
        "flowchart LR\nsubgraph workers [Workers]\na(A)\n";
    static const char bad_style[] =
        "flowchart LR\na(A)\nstyle a fill:not-a-color\n";
    FlowGraph graph = {0};
    CHECK(!verse_flow_parse(&graph, bad_endpoint,
                            bad_endpoint + strlen(bad_endpoint)));
    graph = (FlowGraph){0};
    CHECK(!verse_flow_parse(&graph, unclosed_group,
                            unclosed_group + strlen(unclosed_group)));
    graph = (FlowGraph){0};
    CHECK(!verse_flow_parse(&graph, bad_style, bad_style + strlen(bad_style)));
    return 0;
}

static int capacity(void)
{
    char source[512] = "flowchart\n";
    size_t used = strlen(source);
    for (unsigned i = 0; i < FLOW_ITEMS + 1U; ++i) {
        int written = snprintf(source + used, sizeof(source) - used,
                               "node%u\n", i);
        CHECK(written > 0 && (size_t)written < sizeof(source) - used);
        used += (size_t)written;
    }
    FlowGraph graph = {0};
    CHECK(!verse_flow_parse(&graph, source, source + used));
    CHECK(graph.count == FLOW_ITEMS);
    return 0;
}

int main(void)
{
    return flow_semantics() || theme_semantics() || colors() || malformed() ||
           capacity();
}
