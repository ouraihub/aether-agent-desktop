#ifndef AETHER_VERSE_TABLE_VIEW_H
#define AETHER_VERSE_TABLE_VIEW_H

#include "aether/markdown/document.h"
#include "markdown.h"

void verse_table_view_add(lv_obj_t *document, const char *source,
                          const char *first,
                          const AetherMarkdownTableBlock *block,
                          const VerseTheme *theme, const VerseFonts *fonts);

/* Row indexes skip the Markdown divider. Returns the cell in display
 * coordinates, clipped to the table but not its document viewport, so paper
 * can reveal an offscreen caret. Call after LVGL has updated layout. */
bool verse_table_view_cell_area(lv_obj_t *table, uint32_t row, uint32_t column,
                                lv_area_t *area);

#endif
