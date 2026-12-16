#ifndef AETHER_VERSE_PALETTES_H
#define AETHER_VERSE_PALETTES_H

#include <stdbool.h>

#include "markdown.h"

enum {
    VERSE_UI_COUNT = 14,
    VERSE_CODE_COUNT = 16,
    VERSE_UI_DEFAULT = 0,
    VERSE_CODE_FOLLOW = 0
};

void verse_palette(VerseTheme *out, int ui, int code);
const char *verse_ui_name(int ui);
const char *verse_code_name(int code);
void verse_load_preferences(int *ui, int *code);
bool verse_save_preferences(int ui, int code);

#endif
