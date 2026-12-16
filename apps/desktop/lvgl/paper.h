#ifndef VERSE_PAPER_H
#define VERSE_PAPER_H

#include "markdown.h"
#include "notebook.h"

/* One entry per visible scalar plus one stop per line (including empty
 * ones). Each extra line consumes at least one LF in the bounded input. */
typedef struct PaperStop {
    int32_t pos, x, y, width, height;
    uint32_t letter, color;
    const lv_font_t *font;
    bool strike, code;
} PaperStop;

typedef struct PaperLine {
    lv_obj_t *group;
    int first, end;
    int32_t limit;
} PaperLine;

typedef struct PaperMap {
    const char *source; /* Borrowed only while parsing. */
    int32_t scalar[NOTE_BYTES];
    PaperLine lines[NOTE_BYTES];
    PaperStop stops[NOTE_BYTES + 1];
    int count, used;
} PaperMap;

void paper_line(lv_obj_t *group, const char *text, uint32_t length);
bool paper_span(lv_obj_t *group, const char *text, uint32_t length,
                const lv_font_t *font, uint32_t color, bool strike, bool code);
int paper_index(const PaperMap *map, int32_t pos);
int paper_nearest(const PaperMap *map, int32_t x, int32_t y);
#endif
