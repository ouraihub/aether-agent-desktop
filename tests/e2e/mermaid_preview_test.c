#include "mermaid.h"

#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s: %s\n", __FILE__, __LINE__, name, #expr); \
        return 1; \
    } \
} while (0)

typedef struct PreviewCase {
    const char *name, *source, *first, *second;
} PreviewCase;

static const PreviewCase cases[] = {
    {"flowchart", "---\nconfig:\n  theme: forest\n---\n"
     "flowchart LR\nsubgraph branch [Workers]\ndirection TB\n"
     "A[Start] -->|Yes| B{Decide}\nend\nB --> C[Finish]\n"
     "classDef decision fill:#eba,stroke:#333,color:#111\nclass B decision\n",
     "Decide", "Yes"},
    {"sequence", "sequenceDiagram\nactor U as User\nparticipant S as Server\n"
     "autonumber\nloop Until ready\nU->>+S: Fetch & check\n"
     "S-->>-U: Ready\nend\nNote over U,S: Done\n", "Server", "Done"},
    {"class", "classDiagram\nclass Animal {\n+String name\n+eat()\n}\n"
     "Animal <|-- Duck\n", "Animal", "+String name"},
    {"state", "stateDiagram-v2\n[*] --> Idle\nIdle --> Busy: run\n"
     "Busy --> Idle: done\nIdle --> [*]\n", "Busy", "done"},
    {"ER", "erDiagram\nCUSTOMER ||--o{ ORDER : places\nCUSTOMER {\n"
     "int id PK\nstring name\n}\n", "CUSTOMER", "places"},
    {"gantt", "gantt\ntitle Release\ndateFormat YYYY-MM-DD\naxisFormat %m/%d\n"
     "section Build\nCode :done, code, 2026-02-03, 3d\n"
     "Ship :milestone, after code, 0d\n", "Release", "Ship"},
    {"journey", "journey\ntitle Editor journey\nsection Drafting\n"
     "Type a note: 5: Author\nReview: 3: Author, Editor\n",
     "Editor journey", "Type a note"},
    {"mindmap", "mindmap\n  root((Project))\n    Plan\n      Milestones\n"
     "    Launch\n", "Project", "Milestones"},
    {"timeline", "timeline\ntitle Product roadmap\nsection Spring\n"
     "March : Gather feedback : Review\nApril : Ship\n", "March", "Ship"},
    {"quadrant", "quadrantChart\ntitle Priorities\nx-axis Low --> High\n"
     "y-axis Small --> Large\nquadrant-1 Schedule\nBeta: [0.72, 0.66]\n",
     "Priorities", "Beta"},
    {"gitGraph", "gitGraph\ncommit id: \"base\"\nbranch feature\n"
     "commit id: \"draft\"\ncheckout main\nmerge feature id: \"release\"\n",
     "feature", "release"},
    {"pie", "pie showData\ntitle Results\n\"通过\" : 8\n\"Other\" : 2\n",
     "Results", "通过"},
};

static lv_obj_t *find_label(lv_obj_t *root, const char *text)
{
    if (lv_obj_check_type(root, &lv_label_class) &&
        strstr(lv_label_get_text(root), text)) return root;
    uint32_t count = lv_obj_get_child_count(root);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_t *found = find_label(lv_obj_get_child(root, (int32_t)i), text);
        if (found) return found;
    }
    return NULL;
}

static lv_obj_t *find_image(lv_obj_t *root)
{
    if (lv_obj_check_type(root, &lv_image_class)) return root;
    uint32_t count = lv_obj_get_child_count(root);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_t *found = find_image(lv_obj_get_child(root, (int32_t)i));
        if (found) return found;
    }
    return NULL;
}

static int render_case(lv_obj_t *screen, const PreviewCase *test,
                       const VerseTheme *theme, const VerseFonts *fonts)
{
    const char *name = test->name;
    CHECK(verse_mermaid_render(screen, test->source,
                               test->source + strlen(test->source), theme, fonts));
    lv_obj_t *viewport = lv_obj_get_child(screen, -1);
    lv_obj_update_layout(screen);
    lv_obj_t *image = find_image(viewport);
    CHECK(image);
    lv_image_header_t header;
    CHECK(lv_image_decoder_get_info(lv_image_get_src(image), &header) == LV_RESULT_OK);
    CHECK(header.w > 0 && header.h > 0);
    lv_obj_t *first = find_label(viewport, test->first);
    lv_obj_t *second = find_label(viewport, test->second);
    CHECK(first && second && first != second);
    lv_area_t graphic, a, b;
    lv_obj_get_coords(image, &graphic);
    lv_obj_get_coords(first, &a);
    lv_obj_get_coords(second, &b);
    CHECK(a.x1 >= graphic.x1 && a.y1 >= graphic.y1);
    CHECK(b.x1 >= graphic.x1 && b.y1 >= graphic.y1);
    CHECK(a.x2 <= graphic.x2 && a.y2 <= graphic.y2);
    CHECK(b.x2 <= graphic.x2 && b.y2 <= graphic.y2);
    fprintf(stderr, "delete %s\\n", test->name);
    lv_obj_delete(viewport);
    fprintf(stderr, "deleted %s\\n", test->name);
    return 0;
}

static int rejected(lv_obj_t *screen, const VerseTheme *theme, const VerseFonts *fonts)
{
    static const char *const sources[] = {
        "not-a-diagram\nflowchart LR\na --> b\n",
        "flowchart LR\nsubgraph foo\na --> b\n",
        "sequenceDiagram\nloop missing close\nAlice->>Bob: hi\n",
        "gantt\nBad : demo, 2025-02-29, 1d\n",
        "gantt\nA : a, after b, 1d\nB : b, after a, 1d\n",
        "journey\nBroken: 8: Actor\n",
        "quadrantChart\nOutside: [1.1, 0.5]\n",
        "gitGraph\ncheckout missing\ncommit\n",
        "pie\n\"Negative\" : -1\n",
        "%%{init:{\"themeCSS\":\"anything\"}}%%\nflowchart LR\na --> b\n",
    };
    for (size_t i = 0; i < sizeof(sources) / sizeof(*sources); ++i) {
        const char *name = sources[i];
        CHECK(!verse_mermaid_render(screen, name, name + strlen(name), theme, fonts));
        CHECK(lv_obj_get_child_count(screen) == 0);
    }
    return 0;
}

int main(void)
{
    setvbuf(stderr, NULL, _IONBF, 0);
    lv_init();
    lv_display_t *display = lv_display_create(1000, 800);
    if (!display) return 1;
    lv_obj_t *screen = lv_display_get_screen_active(display);
    const VerseTheme theme = {.paper = 0xffffff, .raised = 0xeeeeee,
        .ink = 0x181818, .muted = 0x505050, .line = 0x444444,
        .accent = 0x145b52, .soft = 0xe0e0e0, .accent_soft = 0xdcece5};
    const VerseFonts fonts = {.ui = &lv_font_montserrat_16,
        .body = &lv_font_montserrat_16, .bold = &lv_font_montserrat_16,
        .caption = &lv_font_montserrat_16};
    int result = 0;
    for (size_t i = 0; !result && i < sizeof(cases) / sizeof(*cases); ++i) {
        fprintf(stderr, "preview %s\\n", cases[i].name);
        result = render_case(screen, &cases[i], &theme, &fonts);
    }
    if (!result) result = rejected(screen, &theme, &fonts);
    fprintf(stderr, "delete display\\n");
    lv_display_delete(display);
    /* LV_USE_OS=WINDOWS owns a global waitable timer; process exit is the
       bounded cleanup boundary for this headless-only test binary. */
    return result;
}
