#ifndef AETHER_VERSE_MERMAID_THEME_H
#define AETHER_VERSE_MERMAID_THEME_H

#include "mermaid.h"

/* Consume an optional diagram-local configuration, borrowing the source. */
bool verse_mermaid_theme(const char **first, const char *after,
                         VerseTheme *theme, bool *configured);

/* Interpret a color as data; never pass arbitrary CSS into the SVG decoder. */
bool verse_mermaid_color(const char *first, const char *after,
                         uint32_t *color);

#endif
