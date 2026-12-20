#ifndef VERSE_PAPER_H
#define VERSE_PAPER_H

#include "markdown.h"
#include "aether/markdown/document.h"

typedef struct VerseApp VerseApp;

/* One entry per visible scalar plus one stop per line (including empty
 * ones). Each extra line consumes at least one LF in the bounded input. */
typedef struct PaperStop {
    int32_t pos, x, y, width, height;
    uint32_t letter, color;
    const lv_font_t *font;
    lv_text_decor_t decor;
    uint32_t background;
    lv_opa_t background_opa;
} PaperStop;

typedef struct PaperLine {
    lv_obj_t *group;
    int first, end;
    int32_t limit;
} PaperLine;

typedef struct PaperMap {
    const char *source; /* Borrowed only while parsing. */
    int32_t scalar[AETHER_MARKDOWN_BYTES];
    PaperLine lines[AETHER_MARKDOWN_BYTES];
    PaperStop stops[AETHER_MARKDOWN_BYTES + 1];
    int count, used;
} PaperMap;

void paper_line(lv_obj_t *group, const char *text, uint32_t length);
bool paper_span(lv_obj_t *group, const char *text, uint32_t length,
                const lv_font_t *font, uint32_t color, lv_text_decor_t decor,
                uint32_t background, lv_opa_t background_opa);
int paper_index(const PaperMap *map, int32_t pos);
int paper_nearest(const PaperMap *map, int32_t x, int32_t y);
bool paper_task_pointer(VerseApp *app, unsigned int msg, intptr_t data);
void paper_toggle_task(VerseApp *app, lv_obj_t *checkbox);
void paper_task_checkbox(lv_event_t *event);
void paper_update_selection_ui(VerseApp *app);
#endif
