#ifndef AETHER_VERSE_MARKDOWN_H
#define AETHER_VERSE_MARKDOWN_H

#include <stdint.h>

#include <lvgl/lvgl.h>

typedef struct VerseApp VerseApp;

#include "aether/markdown/inline.h"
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
    uint32_t soft, accent_ink, accent_soft, inline_code, strong, seal;
    uint32_t selection, code_ink, keyword, string, number, comment, function;
} VerseTheme;

/* Borrowed until the last display has been destroyed. */
typedef struct VerseFonts {
    const lv_font_t *ui, *body, *bold, *italic, *bold_italic;
    const lv_font_t *h1, *h2, *h1_italic, *h2_italic, *code, *caption;
} VerseFonts;

typedef struct VerseInlineView {
    const char *source;
    const AetherMdInline *model;
    const VerseTheme *theme;
    const VerseFonts *fonts;
    VerseApp *app;
} VerseInlineView;


void verse_inline(lv_obj_t *parent, const char *text, uint32_t length,
                  const VerseInlineView *view, const lv_font_t *base);
void verse_code_line(lv_obj_t *row, const char *line, uint32_t length,
                     uint32_t number, const VerseTheme *theme,
                     const VerseFonts *fonts);
void verse_markdown_render(lv_obj_t *document, const VerseInlineView *view);

#endif
