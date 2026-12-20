#include "mermaid_quadrant.h"
#include "mermaid_svg.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define QC_SOURCE 4096u
#define QC_POINTS 32u
#define QC_LABEL 80u
#define QC_SVG_CAP 8192u
#define QC_W 560
#define QC_H 460

typedef struct Point { char label[QC_LABEL]; float x, y; } Point;
typedef struct Svg { char data[QC_SVG_CAP]; size_t used; } Svg;

static bool add(Svg *svg, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vsnprintf(svg->data + svg->used, sizeof(svg->data) - svg->used,
                      format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof(svg->data) - svg->used) return false;
    svg->used += (size_t)n;
    return true;
}


static bool copy_label(char *out, size_t cap, const char *start, size_t len)
{
    while (len && (start[len - 1] == ' ' || start[len - 1] == '\t')) --len;
    while (len && (*start == ' ' || *start == '\t')) { ++start; --len; }
    if (!len || len >= cap) return false;
    for (size_t i = 0; i < len; ++i) {
        if ((unsigned char)start[i] < 0x20u ||
            (unsigned char)start[i] == 0x7fu) return false;
    }
    memcpy(out, start, len); out[len] = '\0'; return true;
}

bool verse_mermaid_quadrant(lv_obj_t *parent, const char *first,
                            const char *after, const VerseTheme *theme,
                            const VerseFonts *fonts)
{
    if (!parent || !first || !after || after < first || !theme || !fonts ||
        (size_t)(after - first) > QC_SOURCE) return false;
    char title[QC_LABEL] = "", xleft[QC_LABEL] = "", xright[QC_LABEL] = "";
    char ybottom[QC_LABEL] = "", ytop[QC_LABEL] = "";
    char quadrants[4][QC_LABEL] = {{0}};
    Point points[QC_POINTS] = {{0}};
    unsigned count = 0;
    bool header = false;
    bool x_seen = false, y_seen = false;
    for (const char *line = first; line < after;) {
        const char *next = memchr(line, '\n', (size_t)(after - line));
        const char *end = next ? next : after;
        if (end > line && end[-1] == '\r') --end;
        while (line < end && (*line == ' ' || *line == '\t')) ++line;
        while (end > line && (end[-1] == ' ' || end[-1] == '\t')) --end;
        if (line < end) {
            if (!header) {
                if ((size_t)(end - line) != 13 || memcmp(line, "quadrantChart", 13)) return false;
                header = true;
            } else if ((size_t)(end - line) >= 6 && !memcmp(line, "title ", 6)) {
                if (title[0] ||
                    !copy_label(title, sizeof(title), line + 6,
                                (size_t)(end - line - 6))) return false;
            } else if ((size_t)(end - line) >= 7 && !memcmp(line, "x-axis ", 7)) {
                if (x_seen) return false;
                x_seen = true;
                const char *arrow = NULL;
                for (const char *q = line + 7; (size_t)(end - q) >= 3; ++q) {
                    if (!memcmp(q, "-->", 3)) { arrow = q; break; }
                }
                if (arrow) {
                    if (!copy_label(xleft, sizeof(xleft), line + 7,
                                    (size_t)(arrow - line - 7)) ||
                        !copy_label(xright, sizeof(xright), arrow + 3,
                                    (size_t)(end - arrow - 3))) return false;
                } else if (!copy_label(xleft, sizeof(xleft), line + 7,
                                       (size_t)(end - line - 7))) return false;
            } else if ((size_t)(end - line) >= 7 && !memcmp(line, "y-axis ", 7)) {
                if (y_seen) return false;
                y_seen = true;
                const char *arrow = NULL;
                for (const char *q = line + 7; (size_t)(end - q) >= 3; ++q) {
                    if (!memcmp(q, "-->", 3)) { arrow = q; break; }
                }
                if (arrow) {
                    if (!copy_label(ybottom, sizeof(ybottom), line + 7,
                                    (size_t)(arrow - line - 7)) ||
                        !copy_label(ytop, sizeof(ytop), arrow + 3,
                                    (size_t)(end - arrow - 3))) return false;
                } else if (!copy_label(ybottom, sizeof(ybottom), line + 7,
                                       (size_t)(end - line - 7))) return false;
            } else if ((size_t)(end - line) > 11 && !memcmp(line, "quadrant-", 9) &&
                       line[9] >= '1' && line[9] <= '4' && line[10] == ' ') {
                unsigned q = (unsigned)(line[9] - '1');
                if (q > 3 || quadrants[q][0] ||
                    !copy_label(quadrants[q], sizeof(quadrants[q]), line + 11,
                                (size_t)(end - line - 11))) return false;
            } else {
                const char *colon = memchr(line, ':', (size_t)(end - line));
                const char *open = colon ? memchr(colon, '[', (size_t)(end - colon)) : NULL;
                const char *comma = open ? memchr(open, ',', (size_t)(end - open)) : NULL;
                const char *close = comma ? memchr(comma, ']', (size_t)(end - comma)) : NULL;
                if (!colon || !open || !comma || !close || count >= QC_POINTS) return false;
                Point *point = &points[count];
                if (!copy_label(point->label, sizeof(point->label), line,
                                (size_t)(colon - line))) return false;
                char number[32];
                const char *xstart = open + 1;
                const char *xend = comma;
                while (xstart < xend && (*xstart == ' ' || *xstart == '\t')) ++xstart;
                while (xend > xstart && (xend[-1] == ' ' || xend[-1] == '\t')) --xend;
                size_t n = (size_t)(xend - xstart);
                if (!n || n >= sizeof(number)) return false;
                memcpy(number, xstart, n); number[n] = '\0';
                char *tail = NULL; point->x = strtof(number, &tail);
                if (!tail || *tail || !isfinite(point->x) ||
                    point->x < 0.0f || point->x > 1.0f) return false;
                const char *ystart = comma + 1;
                const char *yend = close;
                while (ystart < yend && (*ystart == ' ' || *ystart == '\t')) ++ystart;
                while (yend > ystart && (yend[-1] == ' ' || yend[-1] == '\t')) --yend;
                n = (size_t)(yend - ystart);
                if (!n || n >= sizeof(number)) return false;
                memcpy(number, ystart, n); number[n] = '\0';
                point->y = strtof(number, &tail);
                if (!tail || *tail || !isfinite(point->y) ||
                    point->y < 0.0f || point->y > 1.0f || close + 1 != end) return false;
                ++count;
            }
        }
        line = next ? next + 1 : after;
    }
    if (!header) return false;
    Svg svg = {{0}, 0};
    if (!add(&svg,
             "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" "
             "viewBox=\"0 0 %d %d\"><rect x=\"68\" y=\"58\" width=\"456\" "
             "height=\"330\" fill=\"#%06x\" fill-opacity=\"0.10\" stroke=\"#%06x\" "
             "stroke-width=\"2\"/><path d=\"M296 58V388M68 223H524\" "
             "stroke=\"#%06x\" stroke-width=\"2\"/>",
             QC_W, QC_H, QC_W, QC_H, theme->accent & 0xffffffu,
             theme->line & 0xffffffu, theme->line & 0xffffffu)) return false;
    for (unsigned i = 0; i < count; ++i) {
        int x = 68 + (int)(points[i].x * 456.0f);
        int y = 388 - (int)(points[i].y * 330.0f);
        if (!add(&svg, "<circle cx=\"%d\" cy=\"%d\" r=\"5\" fill=\"#%06x\"/>",
                 x, y, theme->accent & 0xffffffu)) return false;
    }
    if (!add(&svg, "</svg>")) return false;
    lv_obj_t *canvas = verse_mermaid_canvas(parent, QC_W, QC_H);
    if (!canvas) return false;
    if (!verse_mermaid_svg_render(canvas, svg.data, QC_W, QC_H)) {
        lv_obj_delete(canvas);
        return false;
    }
    if (title[0]) {
        verse_mermaid_label(canvas, title, 70, 8, 420, fonts->h2,
                            theme->ink, LV_TEXT_ALIGN_CENTER);
    }
    for (unsigned i = 0; i < 4; ++i) if (quadrants[i][0]) {
        int x = i == 0 || i == 3 ? 300 : 72;
        int y = i < 2 ? 62 : 229;
        verse_mermaid_label(canvas, quadrants[i], x, y, 220, fonts->caption,
                            theme->muted, LV_TEXT_ALIGN_CENTER);
    }
    if (xleft[0]) {
        verse_mermaid_label(canvas, xleft, 68, 394, 190, fonts->caption,
                            theme->ink, LV_TEXT_ALIGN_LEFT);
    }
    if (xright[0]) {
        verse_mermaid_label(canvas, xright, 332, 394, 190, fonts->caption,
                            theme->ink, LV_TEXT_ALIGN_RIGHT);
    }
    if (ybottom[0]) {
        verse_mermaid_label(canvas, ybottom, 70, 201, 210, fonts->caption,
                            theme->ink, LV_TEXT_ALIGN_CENTER);
    }
    if (ytop[0]) {
        verse_mermaid_label(canvas, ytop, 310, 201, 210, fonts->caption,
                            theme->ink, LV_TEXT_ALIGN_CENTER);
    }
    for (unsigned i = 0; i < count; ++i) {
        int x = 68 + (int)(points[i].x * 456.0f) - 52;
        int y = 388 - (int)(points[i].y * 330.0f) + 6;
        verse_mermaid_label(canvas, points[i].label, x, y, 104, fonts->caption,
                            theme->ink, LV_TEXT_ALIGN_CENTER);
    }
    return true;
}
