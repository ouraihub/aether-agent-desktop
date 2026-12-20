#include "mermaid_svg.h"

#include <src/misc/cache/instance/lv_image_cache.h>
#include <string.h>

typedef struct MermaidSvgSource {
    lv_image_dsc_t image;
    char *data;
} MermaidSvgSource;

static void release_svg(lv_event_t *event)
{
    MermaidSvgSource *source = lv_event_get_user_data(event);
    lv_image_cache_drop(&source->image);
    lv_free(source->data);
    lv_free(source);
}

lv_obj_t *verse_mermaid_canvas(lv_obj_t *parent, int32_t width,
                               int32_t height)
{
    if (!parent || width <= 0 || height <= 0) return NULL;
    lv_obj_t *canvas = lv_obj_create(parent);
    if (!canvas) return NULL;
    lv_obj_remove_style_all(canvas);
    lv_obj_set_size(canvas, width, height);
    lv_obj_set_pos(canvas, 0, 0);
    lv_obj_set_layout(canvas, LV_LAYOUT_NONE);
    lv_obj_set_scrollable(canvas, false);
    lv_obj_set_clickable(canvas, false);
    lv_obj_set_style_bg_opa(canvas, LV_OPA_TRANSP, 0);
    return canvas;
}

bool verse_mermaid_svg_render(lv_obj_t *canvas, const char *svg,
                              uint32_t width, uint32_t height)
{
    if (!canvas || !svg || width == 0 || height == 0 || width > 4095U ||
        height > 4095U || width * height > 3000000U) return false;
    size_t size = strlen(svg);
    if (size == 0 || size > 65535U) return false;
    MermaidSvgSource *source = lv_malloc_zeroed(sizeof(*source));
    if (!source) return false;
    source->data = lv_malloc(size + 1U);
    if (!source->data) {
        lv_free(source);
        return false;
    }
    memcpy(source->data, svg, size + 1U);
    source->image = (lv_image_dsc_t){
        .header = {.magic = LV_IMAGE_HEADER_MAGIC,
                   .cf = LV_COLOR_FORMAT_RAW,
                   .w = width,
                   .h = height},
        .data_size = (uint32_t)size,
        .data = (const uint8_t *)source->data,
    };
    lv_obj_t *image = lv_image_create(canvas);
    if (!image) {
        lv_free(source);
        return false;
    }
    if (!lv_obj_add_event_cb(image, release_svg, LV_EVENT_DELETE, source)) {
        lv_obj_delete(image);
        lv_free(source->data);
        lv_free(source);
        return false;
    }
    lv_image_set_src(image, &source->image);
    if (lv_image_get_src(image) != &source->image) {
        lv_obj_delete(image);
        return false;
    }
    lv_obj_set_pos(image, 0, 0);
    lv_obj_set_size(image, (int32_t)width, (int32_t)height);
    lv_obj_set_clickable(image, false);
    return true;
}

void verse_mermaid_label(lv_obj_t *canvas, const char *text, int32_t x,
                         int32_t y, int32_t width, const lv_font_t *font,
                         uint32_t color, lv_text_align_t align)
{
    lv_obj_t *label = lv_label_create(canvas);
    if (!label) return;
    lv_obj_set_align(label, LV_ALIGN_TOP_LEFT);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
    lv_obj_set_width(label, width);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_pos(label, x, y);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(label, align, 0);
    lv_obj_set_clickable(label, false);
}
