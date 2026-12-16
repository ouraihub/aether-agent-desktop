#include "palettes.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    VerseTheme theme;
    for (int i = 0; i < VERSE_UI_COUNT; ++i) {
        VerseTheme base;
        verse_palette(&base, i, VERSE_CODE_FOLLOW);
        if (base.paper == base.ink || base.accent == base.accent_ink) {
            return 1;
        }
        for (int j = 1; j < VERSE_CODE_COUNT; ++j) {
            verse_palette(&theme, i, j);
            if (theme.paper != base.paper || theme.inline_code != base.inline_code ||
                theme.code == theme.code_ink) {
                fprintf(stderr, "Palette failure: %d / %d\n", i, j);
                return 2;
            }
        }
    }
    verse_palette(&theme, 0, 14);
    if (theme.paper != 0xfcfcfb || theme.code != 0x282a36) {
        return 3;
    }
    verse_palette(&theme, 7, 0);
    if (theme.paper != 0x1d2025 || theme.code == 0x282a36) {
        return 4;
    }
    verse_palette(&theme, -1, VERSE_CODE_COUNT);
    if (theme.paper != 0xfcfcfb || theme.code != 0xf4f5f3) {
        return 5;
    }
    return 0;
}
