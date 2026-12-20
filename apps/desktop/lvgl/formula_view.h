#ifndef VERSE_FORMULA_VIEW_H
#define VERSE_FORMULA_VIEW_H

#include "markdown.h"

lv_obj_t *verse_formula_view(lv_obj_t *parent, const VerseFonts *fonts,
                             const VerseTheme *theme);
void verse_formula_display(lv_obj_t *view, const char *source, size_t size);

#endif
