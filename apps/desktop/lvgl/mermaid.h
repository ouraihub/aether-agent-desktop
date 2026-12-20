#ifndef AETHER_VERSE_MERMAID_H
#define AETHER_VERSE_MERMAID_H

#include <stdbool.h>

#include "markdown.h"

bool verse_mermaid_render(lv_obj_t *parent, const char *first,
                          const char *after, const VerseTheme *theme,
                          const VerseFonts *fonts);

bool verse_mermaid_flowchart(lv_obj_t *parent, const char *first,
                             const char *after, const VerseTheme *theme,
                             const VerseFonts *fonts);

bool verse_mermaid_sequence(lv_obj_t *parent, const char *first,
                            const char *after, const VerseTheme *theme,
                            const VerseFonts *fonts);

bool verse_mermaid_class(lv_obj_t *parent, const char *first,
                         const char *after, const VerseTheme *theme,
                         const VerseFonts *fonts);

bool verse_mermaid_state(lv_obj_t *parent, const char *first,
                         const char *after, const VerseTheme *theme,
                         const VerseFonts *fonts);

bool verse_mermaid_er(lv_obj_t *parent, const char *first,
                      const char *after, const VerseTheme *theme,
                      const VerseFonts *fonts);

bool verse_mermaid_gantt(lv_obj_t *parent, const char *first,
                         const char *after, const VerseTheme *theme,
                         const VerseFonts *fonts);

bool verse_mermaid_journey(lv_obj_t *parent, const char *first,
                           const char *after, const VerseTheme *theme,
                           const VerseFonts *fonts);

bool verse_mermaid_mindmap(lv_obj_t *parent, const char *first,
                           const char *after, const VerseTheme *theme,
                           const VerseFonts *fonts);

bool verse_mermaid_timeline(lv_obj_t *parent, const char *first,
                            const char *after, const VerseTheme *theme,
                            const VerseFonts *fonts);

bool verse_mermaid_quadrant(lv_obj_t *parent, const char *first,
                            const char *after, const VerseTheme *theme,
                            const VerseFonts *fonts);

bool verse_mermaid_gitgraph(lv_obj_t *parent, const char *first,
                            const char *after, const VerseTheme *theme,
                            const VerseFonts *fonts);

bool verse_mermaid_pie(lv_obj_t *parent, const char *first,
                       const char *after, const VerseTheme *theme,
                       const VerseFonts *fonts);

#endif
