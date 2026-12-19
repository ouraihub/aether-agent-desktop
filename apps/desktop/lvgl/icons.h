#ifndef VERSE_ICONS_H
#define VERSE_ICONS_H

#include <lvgl/lvgl.h>

/* UI thread only. Creates a centered 20 px child using the RGB stroke color.
 * The parent owns the result; returns NULL for an unknown name or failure. */
lv_obj_t *verse_icon(lv_obj_t *parent, const char *name, uint32_t color);

/* UI thread only; image must be a child created by verse_icon. */
void verse_icon_color(lv_obj_t *image, uint32_t color);

#endif
