#include "mermaid_pie.h"
#include "mermaid_svg.h"

#include <math.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define PIE_SOURCE 4096u
#define PIE_SLICES 24u
#define PIE_LABEL 72u
#define PIE_SVG_CAP 12288u
#define PIE_W 560
#define PIE_H 360
#define PIE_CX 178
#define PIE_CY 190
#define PIE_R 130

typedef struct Slice { char label[PIE_LABEL]; double value; } Slice;
typedef struct Svg { char data[PIE_SVG_CAP]; size_t used; } Svg;

static const uint32_t colors[] = {
    0x377eb8u, 0xe41a1cu, 0x4daf4au, 0x984ea3u, 0xff7f00u, 0xa65628u,
    0xf781bfu, 0x999999u, 0x66c2a5u, 0xfc8d62u, 0x8da0cbu, 0xe78ac3u
};

static bool add(Svg *svg, const char *format, ...)
{
    va_list args; va_start(args, format);
    int n = vsnprintf(svg->data + svg->used, sizeof(svg->data) - svg->used,
                      format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof(svg->data) - svg->used) return false;
    svg->used += (size_t)n; return true;
}

static bool label_copy(char *out, const char *start, size_t len)
{
    while (len && (*start == ' ' || *start == '\t')) { ++start; --len; }
    while (len && (start[len - 1] == ' ' || start[len - 1] == '\t')) --len;
    if (len >= PIE_LABEL) return false;
    if (len >= 2 && *start == '"' && start[len - 1] == '"') { ++start; len -= 2; }
    if (!len || len >= PIE_LABEL) return false;
    for (size_t i = 0; i < len; ++i) {
        if ((unsigned char)start[i] < 0x20u ||
            (unsigned char)start[i] == 0x7fu) return false;
    }
    memcpy(out, start, len); out[len] = '\0'; return true;
}

static bool number(const char *start, size_t len, double *value)
{
    char buffer[40];
    while (len && (*start == ' ' || *start == '\t')) { ++start; --len; }
    while (len && (start[len - 1] == ' ' || start[len - 1] == '\t')) --len;
    if (!len || len >= sizeof(buffer)) return false;
    memcpy(buffer, start, len); buffer[len] = '\0';
    char *end = NULL;
    *value = strtod(buffer, &end);
    return end && *end == '\0' && isfinite(*value) && *value > 0.0 &&
           *value <= 1000000000.0;
}


bool verse_mermaid_pie(lv_obj_t *parent, const char *first,
                       const char *after, const VerseTheme *theme,
                       const VerseFonts *fonts)
{
    if (!parent || !first || !after || after < first || !theme || !fonts ||
        (size_t)(after - first) > PIE_SOURCE) return false;
    Slice slices[PIE_SLICES] = {{0}};
    unsigned count = 0;
    double total = 0.0;
    char title[PIE_LABEL] = "";
    bool show_data = false, header = false;
    for (const char *line = first; line < after;) {
        const char *next = memchr(line, '\n', (size_t)(after - line));
        const char *end = next ? next : after;
        if (end > line && end[-1] == '\r') --end;
        while (line < end && (*line == ' ' || *line == '\t')) ++line;
        while (end > line && (end[-1] == ' ' || end[-1] == '\t')) --end;
        if (line < end) {
            if (!header) {
                if ((size_t)(end - line) < 3 || memcmp(line, "pie", 3) ||
                    (line + 3 < end && line[3] != ' ')) return false;
                header = true;
                const char *p = line + 3;
                while (p < end) {
                    while (p < end && *p == ' ') ++p;
                    if (p == end) break;
                    if ((size_t)(end - p) >= 8 && !memcmp(p, "showData", 8) &&
                        (p + 8 == end || p[8] == ' ')) {
                        show_data = true;
                        p += 8;
                    }
                    else if ((size_t)(end - p) >= 6 && !memcmp(p, "title ", 6)) {
                        if (title[0] ||
                            !label_copy(title, p + 6, (size_t)(end - p - 6))) return false;
                        p = end;
                    } else return false;
                }
            } else if ((size_t)(end - line) >= 6 && !memcmp(line, "title ", 6)) {
                if (title[0] ||
                    !label_copy(title, line + 6, (size_t)(end - line - 6))) return false;
            } else {
                const char *colon = memchr(line, ':', (size_t)(end - line));
                if (!colon || count >= PIE_SLICES ||
                    !label_copy(slices[count].label, line, (size_t)(colon - line)) ||
                    !number(colon + 1, (size_t)(end - colon - 1),
                            &slices[count].value)) return false;
                total += slices[count].value;
                if (!isfinite(total) || total > 1.0e12) return false;
                ++count;
            }
        }
        line = next ? next + 1 : after;
    }
    if (!header || !count || total <= 0.0) return false;
    int height = 54 + (int)count * 24 + 14;
    if (height < PIE_H) height = PIE_H;
    if (height > 700) return false;
    Svg svg = {{0}, 0};
    if (!add(&svg,
             "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" "
             "viewBox=\"0 0 %d %d\">", PIE_W, height, PIE_W, height)) return false;
    double angle = -1.5707963267948966;
    for (unsigned i = 0; i < count; ++i) {
        double sweep = slices[i].value / total * 6.283185307179586;
        double end = angle + sweep;
        double x1 = PIE_CX + PIE_R * cos(angle), y1 = PIE_CY + PIE_R * sin(angle);
        double x2 = PIE_CX + PIE_R * cos(end), y2 = PIE_CY + PIE_R * sin(end);
        bool large = sweep > 3.141592653589793;
        if (count > 1 && sweep < 0.000001) return false;
        if (count == 1) {
            if (!add(&svg,
                    "<circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"#%06x\" "
                    "stroke=\"#%06x\" stroke-width=\"2\"/>",
                    PIE_CX, PIE_CY, PIE_R,
                    colors[i % (sizeof(colors) / sizeof(colors[0]))],
                    theme->paper & 0xffffffu)) return false;
        } else if (!add(&svg,
                    "<path d=\"M%d %d L%.4f %.4f A%d %d 0 %d 1 %.4f %.4f Z\" "
                    "fill=\"#%06x\" stroke=\"#%06x\" stroke-width=\"2\"/>",
                    PIE_CX, PIE_CY, x1, y1, PIE_R, PIE_R, large ? 1 : 0,
                    x2, y2, colors[i % (sizeof(colors) / sizeof(colors[0]))],
                    theme->paper & 0xffffffu)) return false;
        angle = end;
    }
    if (!add(&svg, "</svg>")) return false;
    lv_obj_t *canvas = verse_mermaid_canvas(parent, PIE_W, height);
    if (!canvas) return false;
    if (!verse_mermaid_svg_render(canvas, svg.data, PIE_W, (uint32_t)height)) {
        lv_obj_delete(canvas);
        return false;
    }
    if (title[0]) {
        verse_mermaid_label(canvas, title, 14, 8, PIE_W - 28, fonts->h2,
                            theme->ink, LV_TEXT_ALIGN_CENTER);
    }
    for (unsigned i = 0; i < count; ++i) {
        int y = 54 + (int)i * 24;
        if (show_data) {
            double before = 0.0;
            for (unsigned j = 0; j < i; ++j) before += slices[j].value;
            double middle = -1.5707963267948966 +
                            (before + slices[i].value / 2.0) / total *
                            6.283185307179586;
            int tx = PIE_CX + (int)(PIE_R * 0.58 * cos(middle)) - 30;
            int ty = PIE_CY + (int)(PIE_R * 0.58 * sin(middle)) - 10;
            char data[24];
            int data_len = snprintf(data, sizeof(data), "%.2f", slices[i].value);
            if (data_len < 0 || (size_t)data_len >= sizeof(data)) {
                lv_obj_delete(canvas);
                return false;
            }
            verse_mermaid_label(canvas, data, tx, ty, 60, fonts->caption,
                                theme->paper, LV_TEXT_ALIGN_CENTER);
        }
        lv_obj_t *swatch = lv_obj_create(canvas);
        lv_obj_remove_style_all(swatch);
        lv_obj_set_size(swatch, 12, 12);
        lv_obj_set_pos(swatch, 354, y + 4);
        lv_obj_set_style_bg_color(
            swatch, lv_color_hex(colors[i % (sizeof(colors) / sizeof(colors[0]))]), 0);
        lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
        char line[PIE_LABEL + 32];
        int n;
        if (show_data) {
            n = snprintf(line, sizeof(line), "%s: %.2f", slices[i].label,
                         slices[i].value);
        } else {
            n = snprintf(line, sizeof(line), "%s", slices[i].label);
        }
        if (n < 0 || (size_t)n >= sizeof(line)) { lv_obj_delete(canvas); return false; }
        verse_mermaid_label(canvas, line, 372, y, 178, fonts->caption,
                            theme->ink, LV_TEXT_ALIGN_LEFT);
    }
    return true;
}
