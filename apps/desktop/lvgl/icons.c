#include "icons.h"
#include "shell.h"

#include <src/misc/cache/instance/lv_image_cache.h>
#include <string.h>

#define ICON_SIZE 20

typedef struct IconPath {
    const char *name;
    const char *shapes;
} IconPath;

typedef struct IconSource {
    lv_image_dsc_t image;
    uint32_t color;
} IconSource;

/* The decoder uses the descriptor size, but the SVG renderer uses the
 * viewport. Specify both so the 24-unit geometry fits the 20 px image. */
static const char svg_prefix[] = "<svg width=\"20\" height=\"20\" viewBox=\"0 0 24 24\""
                                 " fill=\"none\" stroke=\"#";

/* Titlebar geometry is based on Zig Ink's chrome artwork in src/art.zig. */
static const IconPath paths[] = {
    {"menu", "<path d=\"M4.5 6h15m-15 6h15m-15 6h15\"/>"},
    {"folder-tree", "<path d=\"M3 3v15h7.5M3 7.5h7.5m0-3h3l1.5 1.5h4.5v4.5h-9z"
                    "m0 10.5h3l1.5 1.5h4.5V21h-9z\"/>"},
    {"outline", "<path d=\"M3 4h4m-4 8h4m-4 8h4M10 4h11M10 12h11M10 20h11\"/>"},
    {"file-plus", "<path d=\"M6 3h8l4 4v14H6zM14 3v4h4M12 12v6m-3-3h6\"/>"},
    {"folder-plus", "<path d=\"M3 6h7l2 2h9v11H3zM14 12v6m-3-3h6\"/>"},
    {"sort-asc", "<path d=\"M5 19V5m0 0L2 8m3-3 3 3M11 7h10M11 12h7M11 17h4\"/>"},
    {"file-text", "<path d=\"M6 4h8l4 4v12H6zM14 4v4h4M9 12h6m-6 4h6\"/>"},
    {"search", "<circle cx=\"10.5\" cy=\"10.5\" r=\"5.5\"/>"
                "<path d=\"m14.7 14.7 6.3 6.3\"/>"},
    {"panel-close", "<rect x=\"4\" y=\"4.5\" width=\"16\" height=\"15\" rx=\"1.5\"/>"
                     "<path d=\"M10 4.5v15m6-11-3 3.5 3 3.5\"/>"},
    {"panel-open", "<rect x=\"4\" y=\"4.5\" width=\"16\" height=\"15\" rx=\"1.5\"/>"
                    "<path d=\"M10 4.5v15m3-11 3 3.5-3 3.5\"/>"},
    {"plus", "<path d=\"M12 4.5v15M4.5 12h15\"/>"},
    {"code-source", "<path d=\"m9 5.25-5.25 6.75L9 18.75m6-13.5 5.25 6.75L15 18.75"
                     "M13.5 4.2l-3 15.6\"/>"},
    {"columns", "<rect x=\"3\" y=\"3\" width=\"18\" height=\"18\" rx=\"1.5\"/>"
                 "<path d=\"M12 3v18\"/>"},
    {"ellipsis", "<path d=\"M6 12h.01m5.99 0h.01m5.99 0h.01\" stroke-width=\"3.4\"/>"},
    {"window-minimize", "<path d=\"M4.5 17.25h15\"/>"},
    {"window-maximize", "<path d=\"M4.5 4.5h15v15h-15z\"/>"},
    {"window-restore", "<path d=\"M4 8h12v12H4zm4 0V4h12v12h-4\"/>"},
    {"window-close", "<path d=\"m5.25 5.25 13.5 13.5m0-13.5L5.25 18.75\"/>"},
    /* Editing SVG assets: see LICENSE-TOOLBAR-ICONS.txt. */
    {"undo", "<path d=\"M9 14 4 9l5-5\"/>"
             "<path d=\"M4 9h10.5a5.5 5.5 0 0 1 5.5 5.5 5.5 5.5 0 0 1-5.5 5.5H11\"/>"},
    {"redo", "<path d=\"m15 14 5-5-5-5\"/>"
             "<path d=\"M20 9H9.5A5.5 5.5 0 0 0 4 14.5 5.5 5.5 0 0 0 9.5 20H13\"/>"},
    {"paragraph", "<path d=\"M13 4v16\"/><path d=\"M17 4v16\"/>"
                  "<path d=\"M19 4H9.5a4.5 4.5 0 0 0 0 9H13\"/>"},
    {"bold", "<path d=\"M6 12h8a4 4 0 0 1 0 8H6z\"/>"
             "<path d=\"M6 4h7a4 4 0 0 1 0 8H6z\"/>"},
    {"italic", "<line x1=\"19\" y1=\"4\" x2=\"10\" y2=\"4\"/>"
               "<line x1=\"14\" y1=\"20\" x2=\"5\" y2=\"20\"/>"
               "<line x1=\"15\" y1=\"4\" x2=\"9\" y2=\"20\"/>"},
    {"underline", "<path d=\"M6 4v7a6 6 0 0 0 12 0V4\"/>"
                  "<line x1=\"4\" y1=\"20\" x2=\"20\" y2=\"20\"/>"},
    {"strikethrough", "<path d=\"M16 4H9a3 3 0 0 0-2.83 4\"/>"
                      "<path d=\"M14 12a4 4 0 0 1 0 8H6\"/>"
                      "<line x1=\"4\" y1=\"12\" x2=\"20\" y2=\"12\"/>"},
    {"code", "<path d=\"m8 6-6 6 6 6m8-12 6 6-6 6\"/>"},
    {"square-code", "<path d=\"m10 9-3 3 3 3\"/><path d=\"m14 15 3-3-3-3\"/>"
                    "<rect x=\"3\" y=\"3\" width=\"18\" height=\"18\" rx=\"2\"/>"},
    {"marker-tip", "<path d=\"m14 3-8 9 6 6h2l7-7M6 12l-3 4-1 5h6l4-3\"/>"},
    {"list", "<path d=\"M3 5h.01\"/><path d=\"M3 12h.01\"/><path d=\"M3 19h.01\"/>"
             "<path d=\"M8 5h13\"/><path d=\"M8 12h13\"/><path d=\"M8 19h13\"/>"},
    {"list-ordered", "<path d=\"M11 5h10\"/><path d=\"M11 12h10\"/><path d=\"M11 19h10\"/>"
                     "<path d=\"M4 4h1v5\"/><path d=\"M4 9h2\"/>"
                     "<path d=\"M6.5 20H3.4c0-1 2.6-1.925 2.6-3.5a1.5 1.5 0 0 0-2.6-1.02\"/>"},
    {"list-todo", "<path d=\"M13 5h8\"/><path d=\"M13 12h8\"/><path d=\"M13 19h8\"/>"
                  "<path d=\"m3 17 2 2 4-4\"/>"
                  "<rect x=\"3\" y=\"4\" width=\"6\" height=\"6\" rx=\"1\"/>"},
    {"quote", "<path d=\"M16 3a2 2 0 0 0-2 2v6a2 2 0 0 0 2 2 1 1 0 0 1 1 1v1a2 2 0 0 1-2 2"
              " 1 1 0 0 0-1 1v2a1 1 0 0 0 1 1 6 6 0 0 0 6-6V5a2 2 0 0 0-2-2z\"/>"
              "<path d=\"M5 3a2 2 0 0 0-2 2v6a2 2 0 0 0 2 2 1 1 0 0 1 1 1v1a2 2 0 0 1-2 2"
              " 1 1 0 0 0-1 1v2a1 1 0 0 0 1 1 6 6 0 0 0 6-6V5a2 2 0 0 0-2-2z\"/>"},
    {"check", "<path d=\"m5 12 4 4L19 6\"/>"},
    {"link-horizontal", "<path d=\"M9 7H7a5 5 0 0 0 0 10h2m6-10h2a5 5 0 0 1 0 10h-2"
                        "M8 12h8\"/>"},
    {"image", "<rect width=\"18\" height=\"18\" x=\"3\" y=\"3\" rx=\"2\" ry=\"2\"/>"
              "<circle cx=\"9\" cy=\"9\" r=\"2\"/>"
              "<path d=\"m21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21\"/>"},
    {"table", "<path d=\"M12 3v18\"/><rect width=\"18\" height=\"18\" x=\"3\" y=\"3\" rx=\"2\"/>"
              "<path d=\"M3 9h18\"/><path d=\"M3 15h18\"/>"},
    {"sigma-inline", "<path d=\"M18 6V4H6l6 8-6 8h12v-2\"/>"},
    {"sigma", "<path d=\"M18 7V5a1 1 0 0 0-1-1H6.5a.5.5 0 0 0-.4.8l4.5 6a2 2 0 0 1 0 2.4"
              "l-4.5 6a.5.5 0 0 0 .4.8H17a1 1 0 0 0 1-1v-2\"/>"},
    {"mermaid", "<rect width=\"8\" height=\"8\" x=\"3\" y=\"3\" rx=\"2\"/>"
                "<path d=\"M7 11v4a2 2 0 0 0 2 2h4\"/>"
                "<rect width=\"8\" height=\"8\" x=\"13\" y=\"13\" rx=\"2\"/>"},
    {"minus", "<path d=\"M5 12h14\"/>"},
    {"eraser", "<path d=\"M8 20h12M5.5 17.5l-2-2a2 2 0 0 1 0-2.8l8.2-8.2"
               "a2 2 0 0 1 2.8 0l5 5a2 2 0 0 1 0 2.8L12 20H8zM7 9l8 8\"/>"},
    {"align-left", "<path d=\"M4 5h16M4 12h9M4 19h13\"/>"},
    {"align-center", "<path d=\"M4 5h16M8 12h8M6 19h12\"/>"},
    {"align-right", "<path d=\"M4 5h16M11 12h9M7 19h13\"/>"},
    {"row-above", "<path d=\"M7 18V5m-5 5 5-5 5 5m6 0v8m-4-4h8\"/>"},
    {"row-below", "<path d=\"M7 5v13m-5-5 5 5 5-5m6-3v8m-4-4h8\"/>"},
    {"column-before", "<path d=\"M12 12H2m5-5-5 5 5 5m11-9v8m-4-4h8\"/>"},
    {"column-after", "<path d=\"M2 12h10m-5-5 5 5-5 5m11-9v8m-4-4h8\"/>"},
    {"transpose", "<path d=\"M7 18V5m-4 4 4-4 4 4m6-3v13m-4-4 4 4 4-4\"/>"},
    {"trash", "<path d=\"M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 10v6m4-6v6\"/>"},
};

const char *inline_format_icon(Command action)
{
    switch (action) {
        case BOLD: return "bold";
        case ITALIC: return "italic";
        case UNDERLINE: return "underline";
        case STRIKE: return "strikethrough";
        case INLINE_CODE: return "code";
        case HIGHLIGHT: return "marker-tip";
        case LINK: return "link-horizontal";
        case FORMULA_INLINE: return "sigma-inline";
        case CLEAR_STYLE: return "eraser";
        default: return NULL;
    }
}

static const char *path_for(const char *name)
{
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        if (strcmp(name, paths[i].name) == 0) {
            return paths[i].shapes;
        }
    }
    return NULL;
}

static void write_stroke_color(IconSource *source, uint32_t color)
{
    static const char hex[] = "0123456789abcdef";
    char *out = (char *)(source + 1) + sizeof(svg_prefix) - 1;
    source->color = color;
    for (int shift = 20; shift >= 0; shift -= 4) {
        *out++ = hex[(color >> shift) & 0xfu];
    }
}

static IconSource *make_svg_source(const char *shapes, uint32_t color)
{
    static const char attributes[] = "\" stroke-width=\"2\" stroke-linecap=\"round\""
                                     " stroke-linejoin=\"round\">";
    static const char end[] = "</svg>";
    const size_t shapes_size = strlen(shapes);
    const size_t svg_size = sizeof(svg_prefix) - 1 + 6 + sizeof(attributes) - 1 +
                            shapes_size + sizeof(end) - 1;
    IconSource *source = lv_malloc(sizeof(*source) + svg_size + 1);
    if (!source) {
        return NULL;
    }

    /* The SVG bytes follow their descriptor in the same allocation. */
    char *svg = (char *)(source + 1);
    memcpy(svg, svg_prefix, sizeof(svg_prefix) - 1);
    write_stroke_color(source, color & 0xffffffu);
    char *out = svg + sizeof(svg_prefix) - 1 + 6;
    memcpy(out, attributes, sizeof(attributes) - 1);
    out += sizeof(attributes) - 1;
    memcpy(out, shapes, shapes_size);
    memcpy(out + shapes_size, end, sizeof(end));

    source->image = (lv_image_dsc_t) {
        .header = {
            .magic = LV_IMAGE_HEADER_MAGIC,
            .cf = LV_COLOR_FORMAT_RAW,
            .w = ICON_SIZE,
            .h = ICON_SIZE,
        },
        .data_size = (uint32_t)svg_size,
        .data = (const uint8_t *)svg,
    };
    return source;
}

static void release_svg(lv_event_t *event)
{
    IconSource *source = lv_event_get_user_data(event);
    /* LVGL's parsed SVG cache keys variable sources by descriptor address. */
    lv_image_cache_drop(&source->image);
    lv_free(source);
}

lv_obj_t *verse_icon(lv_obj_t *parent, const char *name, uint32_t color)
{
    const char *shapes = path_for(name);
    if (!shapes) {
        return NULL;
    }
    IconSource *source = make_svg_source(shapes, color);
    if (!source) {
        return NULL;
    }
    lv_obj_t *image = lv_image_create(parent);
    if (!image) {
        lv_free(source);
        return NULL;
    }
    if (!lv_obj_add_event_cb(image, release_svg, LV_EVENT_DELETE, source)) {
        lv_obj_delete(image);
        lv_free(source);
        return NULL;
    }
    lv_obj_set_user_data(image, source);
    lv_obj_set_event_bubble(image, true);
    lv_image_set_src(image, &source->image);
    if (lv_image_get_src(image) != &source->image) {
        lv_obj_delete(image);
        return NULL;
    }
    lv_obj_center(image);
    return image;
}

void verse_icon_color(lv_obj_t *image, uint32_t color)
{
    IconSource *source = lv_obj_get_user_data(image);
    color &= 0xffffffu;
    if (source->color == color) {
        return;
    }
    /* The SVG decoder does not apply the image widget's recolor style. */
    write_stroke_color(source, color);
    lv_image_cache_drop(&source->image);
    lv_obj_invalidate(image);
}
