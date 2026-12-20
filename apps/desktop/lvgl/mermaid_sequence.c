#include "mermaid_sequence.h"
#include "mermaid_svg.h"
#include "mermaid_sequence_model.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define SQ_SVG 32768

typedef struct { char *data; size_t used; bool failed; } SeqSvg;

static int low(int a, int b) { return a < b ? a : b; }
static int high(int a, int b) { return a > b ? a : b; }

static lv_point_t measure(const char *text, const lv_font_t *font)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_EXPAND);
    return size;
}

static const char *row_text(const SeqRow *r, char text[SQ_LABEL + 20])
{
    static const char *const titles[] = {"loop", "alt", "opt", "par"};
    if (r->kind >= LOOP && r->kind <= PAR)
        snprintf(text, SQ_LABEL + 20, "%s%s%s", titles[r->kind - LOOP],
                 *r->label ? "  " : "", r->label);
    else if (r->number) snprintf(text, SQ_LABEL + 20, "%d. %s", r->number, r->label);
    else return r->label;
    return text;
}

static bool layout(Sequence *s, const VerseFonts *f)
{
    s->top = SQ_PAD;
    int names = 0, glyph = 0;
    for (int i = 0; i < s->np; ++i) {
        SeqPerson *p = &s->people[i];
        lv_point_t size = measure(p->label, f->ui);
        p->width = high(94, size.x + 24);
        names = high(names, size.y);
        if (p->actor) glyph = 30;
    }
    for (int i = 0; i < s->nb; ++i) {
        SeqBox *b = &s->boxes[i];
        lv_point_t size = measure(b->label, f->caption);
        if (*b->label) s->top = high(s->top, SQ_PAD + size.y + 8);
        int span = 56 * (b->last - b->first) + 12;
        for (int j = b->first; j <= b->last; ++j) span += s->people[j].width;
        s->people[b->last].width += high(0, size.x + 8 - span);
    }
    s->head = s->top + names + glyph + 16;
    for (int i = 0, x = 0; i < s->np; ++i) {
        int w = s->people[i].width;
        s->people[i].x = x + w / 2;
        x += w + 56;
        s->right = x - 56;
    }
    int stack[SQ_PEOPLE][SQ_DEPTH], active[SQ_PEOPLE] = {0};
    int y = s->head + 14;
    for (int i = 0; i < s->nr; ++i) {
        SeqRow *r = &s->rows[i];
        if (r->kind == END) { r->y = y; y += 12; continue; }
        if (r->kind < END) {
            char text[SQ_LABEL + 20];
            lv_point_t size = measure(row_text(r, text), f->caption);
            r->w = size.x + 8;
            r->h = size.y;
            r->y = y;
        }
        bool msg = r->kind <= DASH_CROSS;
        int a = s->people[r->a].x, b = s->people[r->b].x;
        if (msg) {
            r->x = (a + b - r->w) / 2 + (a == b ? SQ_SELF / 2 : 0);
            if (*r->label || r->number) r->y += r->h + 4;
            else r->h = 0;
            if (a == b) s->right = high(s->right, a + SQ_SELF + 36);
            y = r->y + (a == b ? 22 : 0) + 14;
        } else if (r->kind <= OVER_NOTE) {
            r->w += 16;
            if (a != b) r->w = high(r->w, high(a, b) - low(a, b) + 24);
            r->h += 14;
            r->x = r->kind == LEFT_NOTE ? a - 14 - r->w : r->kind == RIGHT_NOTE ? a + 14 :
                   (a + b - r->w) / 2;
            y += r->h + 10;
        } else if (r->kind < END) {
            s->right = high(s->right, r->w + 20);
            y += r->h + 14;
        }
        if (r->kind <= OVER_NOTE) {
            s->left = low(s->left, r->x);
            s->right = high(s->right, r->x + r->w);
        }
        int who = r->sign > 0 ? r->b : r->a;
        int at = msg ? r->y + (a == b && r->sign > 0 ? 22 : 0) : y - 14;
        r->from = a + 4 * high(0, active[r->a] - 1);
        if (r->kind == ON || r->sign > 0) {
            if (active[who] == SQ_DEPTH) return false;
            int level = active[who]++;
            stack[who][level] = s->na;
            s->bars[s->na++] = (SeqBar){s->people[who].x + 4 * level - 4, at, 0};
        }
        r->to = b + 4 * high(0, active[r->b] - 1);
        if (msg) {
            int dir = a <= b ? 4 : -4;
            if (active[r->a] > (r->sign > 0 && a == b ? 1 : 0)) r->from += dir;
            if (active[r->b]) r->to += a == b ? 4 : -dir;
        }
        if (r->kind == OFF || r->sign < 0) {
            if (!active[who]) return false;
            s->bars[stack[who][--active[who]]].bottom = at;
        }
    }
    s->bottom = y + SQ_PAD;
    return true;
}

static void svg(SeqSvg *out, const char *format, ...)
{
    if (out->failed) return;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(out->data + out->used, SQ_SVG - out->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= SQ_SVG - out->used) out->failed = true;
    else out->used += (size_t)n;
}

static unsigned rgb(uint32_t color) { return (unsigned)(color & 0xffffffu); }

static void rect(SeqSvg *o, int x, int y, int w, int h, int radius, uint32_t fill,
                 uint32_t stroke)
{
    svg(o, "<rect x='%d' y='%d' width='%d' height='%d' rx='%d' fill='#%06x' stroke='#%06x'/>",
        x, y, w, h, radius, rgb(fill), rgb(stroke));
}

static void message(SeqSvg *o, const SeqRow *r, int shift, uint32_t ink)
{
    int a = r->from + shift, b = r->to + shift, y = r->y;
    bool self = r->a == r->b;
    bool dash = r->kind == DASH || r->kind == DASH_ARROW || r->kind == DASH_OPEN ||
                r->kind == DASH_CROSS;
    int back = b + (self || a > b ? 8 : -8);
    svg(o, "<g fill='none' stroke='#%06x' stroke-width='1.5' stroke-linejoin='round'>",
        rgb(ink));
    svg(o, "<path d='M%d %d ", a, y);
    if (self) { y += 22; svg(o, "H%d V%d ", high(a, b) + SQ_SELF, y); }
    svg(o, "H%d'%s/>", b, dash ? " stroke-dasharray='5 4'" : "");
    if (r->kind == ARROW || r->kind == DASH_ARROW)
        svg(o, "<path d='M%d %d L%d %d L%d %d Z' fill='#%06x'/>",
            back, y - 4, b, y, back, y + 4, rgb(ink));
    else if (r->kind == OPEN || r->kind == DASH_OPEN)
        svg(o, "<path d='M%d %d L%d %d L%d %d'/>", back, y - 4, b, y, back, y + 4);
    else if (r->kind == CROSS || r->kind == DASH_CROSS)
        svg(o, "<path d='M%d %d l8 8 m0 -8 l-8 8'/>", b - 4, y - 4);
    svg(o, "</g>");
}

static void geometry(SeqSvg *o, const Sequence *s, const VerseTheme *t, int shift,
                     int width)
{
    svg(o, "<svg xmlns='http://www.w3.org/2000/svg' width='%d' height='%d' "
           "viewBox='0 0 %d %d'>", width, s->bottom, width, s->bottom);
    for (int i = 0; i < s->nb; ++i) {
        const SeqBox *b = &s->boxes[i];
        const SeqPerson *a = &s->people[b->first], *z = &s->people[b->last];
        int l = a->x - a->width / 2 - 10, r = z->x + z->width / 2 + 10;
        svg(o, "<rect x='%d' y='6' width='%d' height='%d' rx='6' stroke='#%06x' ",
            l + shift, r - l, s->bottom - 12, rgb(t->line));
        if (!b->opacity) svg(o, "fill='none'/>");
        else svg(o, "fill='#%06x' fill-opacity='%d.%02d'/>",
                 rgb(b->color), b->opacity / 100, b->opacity % 100);
    }
    for (int i = 0; i < s->np; ++i) {
        const SeqPerson *p = &s->people[i];
        int x = p->x + shift, y = s->top;
        svg(o, "<path d='M%d %d V%d' fill='none' stroke='#%06x' stroke-dasharray='4 4'/>",
            x, s->head, s->bottom - 10, rgb(t->muted));
        if (p->actor) {
            svg(o, "<g fill='none' stroke='#%06x' stroke-width='1.6'>"
                   "<circle cx='%d' cy='%d' r='5'/>"
                   "<path d='M%d %d v10 l-7 8 m7 -8 l7 8 M%d %d h18'/></g>",
                rgb(t->accent), x, y + 6, x, y + 11, x - 9, y + 15);
        } else rect(o, x - p->width / 2, y, p->width, s->head - y, 6, t->raised, t->line);
    }
    for (int i = 0; i < s->nr; ++i) {
        const SeqRow *r = &s->rows[i];
        int x = SQ_PAD + 12 * r->depth, right = width - x;
        if (r->kind >= LOOP && r->kind <= PAR)
            svg(o, "<rect x='%d' y='%d' width='%d' height='%d' fill='none' stroke='#%06x'/>",
                x, r->y, right - x, s->rows[r->close].y - r->y, rgb(t->accent));
        else if (r->kind == BRANCH)
            svg(o, "<path d='M%d %d H%d' fill='none' stroke='#%06x' stroke-dasharray='4 4'/>",
                x, r->y, right, rgb(t->accent));
        if (r->kind >= LOOP && r->kind <= BRANCH && (r->kind != BRANCH || *r->label))
            rect(o, x, r->y, r->w + 12, r->h + 8, 0, t->raised, t->accent);
    }
    for (int i = 0; i < s->na; ++i) {
        const SeqBar *b = &s->bars[i];
        int end = b->bottom ? b->bottom : s->bottom - 10;
        rect(o, b->x + shift, b->y, 8, high(4, end - b->y), 0, t->accent_soft, t->accent);
    }
    for (int i = 0; i < s->nr; ++i) {
        const SeqRow *r = &s->rows[i];
        if (r->kind <= DASH_CROSS) {
            if (r->h) rect(o, r->x + shift, r->y - r->h - 4, r->w, r->h, 0, t->paper, t->paper);
            message(o, r, shift, t->ink);
        } else if (r->kind <= OVER_NOTE)
            rect(o, r->x + shift, r->y, r->w, r->h, 3, t->accent_soft, t->accent);
    }
    svg(o, "</svg>");
}

static void labels(lv_obj_t *canvas, const Sequence *s, const VerseTheme *t,
                   const VerseFonts *f, int shift)
{
    for (int i = 0; i < s->nb; ++i) {
        const SeqBox *b = &s->boxes[i];
        const SeqPerson *a = &s->people[b->first], *z = &s->people[b->last];
        int l = a->x - a->width / 2, r = z->x + z->width / 2;
        if (*b->label) verse_mermaid_label(canvas, b->label, l + shift - 6, 9, r - l + 12,
                                           f->caption, t->muted, LV_TEXT_ALIGN_CENTER);
    }
    for (int i = 0; i < s->np; ++i) {
        const SeqPerson *p = &s->people[i];
        int h = measure(p->label, f->ui).y;
        int y = p->actor ? s->head - h - 6 : (s->head + s->top - h) / 2;
        verse_mermaid_label(canvas, p->label, p->x - p->width / 2 + shift, y,
                            p->width, f->ui, t->ink, LV_TEXT_ALIGN_CENTER);
    }
    for (int i = 0; i < s->nr; ++i) {
        const SeqRow *r = &s->rows[i];
        if (r->kind >= END) continue;
        char buffer[SQ_LABEL + 20];
        const char *text = row_text(r, buffer);
        if (!*text) continue;
        int x = r->x + shift, y = r->y;
        if (r->kind <= DASH_CROSS) y -= r->h + 4;
        else if (r->kind <= OVER_NOTE) y += 7;
        else { x = SQ_PAD + 12 * r->depth + 6; y += 4; }
        verse_mermaid_label(canvas, text, x, y, r->w, f->caption, t->ink,
                            LV_TEXT_ALIGN_CENTER);
    }
}

bool verse_mermaid_sequence(lv_obj_t *parent, const char *first, const char *after,
                            const VerseTheme *theme, const VerseFonts *fonts)
{
    if (!parent || !theme || !fonts || !first || !after || after <= first ||
        after - first > SQ_SOURCE) return false;
    char source[SQ_SOURCE + 1];
    size_t n = (size_t)(after - first);
    if (memchr(first, '\0', n)) return false;
    memcpy(source, first, n);
    source[n] = '\0';
    Sequence s = {0};
    if (!verse_sequence_parse(&s, source) || !layout(&s, fonts)) return false;
    int margin = SQ_PAD + 12 * s.max_depth + 4;
    int shift = margin - s.left;
    int width = s.right + shift + margin;
    if (width > 16383 || s.bottom > 65535) return false;
    SeqSvg out = {.data = lv_malloc(SQ_SVG)};
    if (!out.data) return false;
    geometry(&out, &s, theme, shift, width);
    lv_obj_t *canvas = out.failed ? NULL : verse_mermaid_canvas(parent, width, s.bottom);
    bool ok = canvas && verse_mermaid_svg_render(canvas, out.data, (uint32_t)width,
                                                (uint32_t)s.bottom);
    lv_free(out.data);
    if (ok) labels(canvas, &s, theme, fonts, shift);
    else if (canvas) lv_obj_delete(canvas);
    return ok;
}
