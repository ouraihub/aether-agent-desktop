#ifndef AETHER_VERSE_MERMAID_GITGRAPH_H
#define AETHER_VERSE_MERMAID_GITGRAPH_H

#include "mermaid.h"

bool verse_mermaid_gitgraph(lv_obj_t *parent, const char *first,
                            const char *after, const VerseTheme *theme,
                            const VerseFonts *fonts);

#endif
