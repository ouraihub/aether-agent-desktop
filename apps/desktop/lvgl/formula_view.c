#include "formula_view.h"
#include "shell.h"
#include "aether/markdown/math.h"

#include <stdlib.h>

typedef struct FormulaView {
    const VerseFonts *fonts;
    const VerseTheme *theme;
    lv_obj_t *canvas, *fallback;
    AetherMathLayout layout;
} FormulaView;

static const lv_font_t *math_font(const VerseFonts *fonts, AetherMathStyle style)
{
    return fonts->math[style.font][style.level];
}

static AetherMathMetrics measure(void *context, uint32_t glyph,
                                 AetherMathStyle style)
{
    FormulaView *view = context;
    const lv_font_t *font = math_font(view->fonts, style);
    int32_t height = lv_font_get_line_height(font);
    return (AetherMathMetrics){
        glyph ? lv_font_get_glyph_width(font, glyph, 0) : 0,
        height - font->base_line, font->base_line, height
    };
}

static void draw_formula(lv_event_t *event)
{
    FormulaView *view = lv_event_get_user_data(event);
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(view->canvas, &area);
    int32_t spare = lv_area_get_width(&area) - view->layout.width;
    int32_t origin = area.x1 + LV_MAX(0, spare / 2);
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.color = lv_color_hex(view->theme->ink);
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = label.color;
    line.round_start = line.round_end = 1;
    for (size_t i = 0; i < view->layout.count; ++i) {
        const AetherMathOp *op = &view->layout.ops[i];
        if (op->kind == AETHER_MATH_GLYPH) {
            label.font = math_font(view->fonts, op->style);
            int32_t height = lv_font_get_line_height(label.font);
            int32_t y = area.y1 + op->y - (height - label.font->base_line);
            if (y > layer->_clip_area.y2 || y + height < layer->_clip_area.y1) {
                continue;
            }
            lv_point_t point = {origin + op->x, y};
            lv_draw_character(layer, &label, &point, op->glyph);
        } else {
            /* Bounded layout coordinates remain exact in LVGL float mode. */
            line.p1.x = (lv_value_precise_t)(origin + op->x);
            line.p1.y = (lv_value_precise_t)(area.y1 + op->y);
            line.p2.x = (lv_value_precise_t)(origin + op->x2);
            line.p2.y = (lv_value_precise_t)(area.y1 + op->y2);
            line.width = op->weight;
            lv_draw_line(layer, &line);
        }
    }
}

static void destroy_view(lv_event_t *event)
{
    FormulaView *view = lv_event_get_user_data(event);
    free(view->layout.ops);
    free(view);
}

lv_obj_t *verse_formula_view(lv_obj_t *parent, const VerseFonts *fonts,
                             const VerseTheme *theme)
{
    FormulaView *view = calloc(1, sizeof(*view));
    if (!view) {
        return NULL;
    }
    lv_obj_t *viewport = shell_panel(parent, LV_PCT(100), LV_SIZE_CONTENT);
    if (!lv_obj_add_event_cb(viewport, destroy_view, LV_EVENT_DELETE, view)) {
        lv_obj_delete(viewport);
        free(view);
        return NULL;
    }
    lv_obj_set_scrollable(viewport, true);
    lv_obj_set_scroll_dir(viewport, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(viewport, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_user_data(viewport, view);
    view->fonts = fonts;
    view->theme = theme;
    view->canvas = shell_panel(viewport, 1, 1);
    lv_obj_set_style_min_width(view->canvas, LV_PCT(100), 0);
    if (!lv_obj_add_event_cb(view->canvas, draw_formula, LV_EVENT_DRAW_MAIN,
                            view)) {
        lv_obj_delete(viewport);
        return NULL;
    }
    view->fallback = shell_label(viewport, "", fonts->body, theme->muted);
    lv_obj_set_width(view->fallback, LV_PCT(100));
    return viewport;
}

static bool lay_out(FormulaView *view, const char *source, size_t size,
                     AetherMathResult *result)
{
    if (size > AETHER_MATH_SOURCE_MAX) {
        *result = AETHER_MATH_LIMIT;
        return false;
    }
    const size_t maximum = 2U * AETHER_MATH_SOURCE_MAX;
    size_t capacity = LV_MAX(view->layout.capacity, size + 16U);
    for (;;) {
        if (capacity > view->layout.capacity) {
            AetherMathOp *ops = realloc(view->layout.ops,
                                       capacity * sizeof(*ops));
            if (!ops) {
                *result = AETHER_MATH_OK;
                return false;
            }
            view->layout.ops = ops;
            view->layout.capacity = capacity;
        }
        *result = aether_markdown_math_layout(source, size, measure, view,
                                             &view->layout);
        if (*result != AETHER_MATH_CAPACITY || capacity == maximum) {
            return *result == AETHER_MATH_OK;
        }
        capacity = LV_MIN(capacity * 2U, maximum);
    }
}

void verse_formula_display(lv_obj_t *viewport, const char *source, size_t size)
{
    FormulaView *view = lv_obj_get_user_data(viewport);
    AetherMathResult result = AETHER_MATH_OK;
    bool valid = size && lay_out(view, source, size, &result);
    lv_obj_set_hidden(view->canvas, !valid);
    lv_obj_set_hidden(view->fallback, valid);
    if (valid) {
        lv_obj_set_size(view->canvas, view->layout.width,
                        LV_MAX(1, view->layout.height));
        lv_obj_invalidate(view->canvas);
    } else if (!size) {
        lv_label_set_text(view->fallback, "空公式块");
    } else {
        const char *reason = result == AETHER_MATH_SYNTAX ? "公式未完成或语法有误" :
            result == AETHER_MATH_UNSUPPORTED ? "含不支持的 LaTeX 命令" :
            result == AETHER_MATH_OK ? "排版内存不足" : "公式超出排版限制";
        if (result == AETHER_MATH_SYNTAX || result == AETHER_MATH_UNSUPPORTED) {
            lv_label_set_text_fmt(view->fallback, "%s（字节 %u）\n%.*s", reason,
                (unsigned)view->layout.error_offset + 1U, (int)size, source);
        } else {
            lv_label_set_text_fmt(view->fallback, "%s\n%.*s", reason,
                                  (int)size, source);
        }
    }
}
