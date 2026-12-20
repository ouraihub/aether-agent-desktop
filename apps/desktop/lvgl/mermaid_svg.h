#ifndef AETHER_VERSE_MERMAID_SVG_H
#define AETHER_VERSE_MERMAID_SVG_H

#include <stdbool.h>
#include <stdint.h>

#include <lvgl/lvgl.h>

/* Creates a transparent, absolute-positioned canvas owned by the parent. */
lv_obj_t *verse_mermaid_canvas(lv_obj_t *parent, int32_t width,
                               int32_t height);

/* Renders bounded, self-contained SVG geometry as one canvas child. */
bool verse_mermaid_svg_render(lv_obj_t *canvas, const char *svg,
                              uint32_t width, uint32_t height);

/* Adds a real LVGL label; user text must never be inserted into SVG. */
void verse_mermaid_label(lv_obj_t *canvas, const char *text, int32_t x,
                         int32_t y, int32_t width, const lv_font_t *font,
                         uint32_t color, lv_text_align_t align);

#endif
