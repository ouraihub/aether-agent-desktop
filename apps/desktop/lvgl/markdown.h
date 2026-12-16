#ifndef AETHER_VERSE_MARKDOWN_H
#define AETHER_VERSE_MARKDOWN_H

#include <stdint.h>

#include <lvgl/lvgl.h>

typedef struct VerseTheme {
    uint32_t chrome;
    uint32_t paper;
    uint32_t raised;
    uint32_t ink;
    uint32_t muted;
    uint32_t line;
    uint32_t accent;
    uint32_t quote;
    uint32_t code;
} VerseTheme;

void verse_markdown_render(lv_obj_t *document, const char *source,
                           const VerseTheme *theme, const lv_font_t *font);

#endif
