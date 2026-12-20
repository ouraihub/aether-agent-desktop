#include "mermaid_class.h"
#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define CLASS_LIMIT 16
#define MEMBER_LIMIT 64
#define EDGE_LIMIT 28
#define TEXT_LIMIT 128
#define SOURCE_LIMIT 16384
#define SVG_LIMIT 16384
#define PAD 20

typedef struct { const char *p, *end; } Span;
typedef struct { int x, y; } Point;
typedef enum { DOWN, UP, RIGHT, LEFT } Direction;
typedef enum { FIELD, METHOD, STEREOTYPE } MemberKind;
typedef enum { NONE, ARROW, TRIANGLE, SOLID_DIAMOND, OPEN_DIAMOND } Marker;
typedef struct {
    char id[TEXT_LIMIT], title[TEXT_LIMIT];
    bool note, declared;
    Point at;
    int w, h, header, fields, methods;
} Box;
typedef struct { int box; MemberKind kind; char text[TEXT_LIMIT]; } Member;
typedef struct {
    int from, to;
    bool dashed;
    Marker ends[2];
    char label[TEXT_LIMIT], count[2][TEXT_LIMIT];
    Point path[4], text, count_at[2];
    int points, label_width, count_width[2];
} Edge;
typedef struct {
    Box boxes[CLASS_LIMIT];
    Member members[MEMBER_LIMIT];
    Edge edges[EDGE_LIMIT];
    int box_count, member_count, edge_count, open, width, height;
    Direction direction;
} Diagram;
typedef struct { char *data; size_t used; } Svg;

static bool space(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static Span trim(Span s)
{
    while (s.p < s.end && space(*s.p)) ++s.p;
    while (s.p < s.end && space(s.end[-1])) --s.end;
    return s;
}

static bool take(Span *s, const char *text)
{
    size_t n = strlen(text);
    if ((size_t)(s->end - s->p) < n || memcmp(s->p, text, n) != 0) return false;
    s->p += n;
    return true;
}

static bool word(Span *s, const char *text)
{
    Span next = *s;
    if (!take(&next, text) || (next.p != next.end && !space(*next.p))) return false;
    *s = trim(next);
    return true;
}

static bool copy_text(char out[TEXT_LIMIT], Span s)
{
    size_t n = (size_t)(s.end - s.p);
    if (!n || n >= TEXT_LIMIT) return false;
    memcpy(out, s.p, n);
    out[n] = 0;
    return true;
}

static bool quoted(Span *s, char quote, char out[TEXT_LIMIT])
{
    if (s->p == s->end || *s->p != quote) return false;
    const char *start = ++s->p;
    const char *end = memchr(start, quote, (size_t)(s->end - start));
    if (!end || !copy_text(out, (Span){start, end})) return false;
    s->p = end + 1;
    return true;
}

static bool id_char(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 128 ||
           (c >= '0' && c <= '9') || c == '_' || c == '-';
}

static int box_id(Diagram *d, Span *s)
{
    char id[TEXT_LIMIT];
    if (s->p != s->end && *s->p == '`') {
        if (!quoted(s, '`', id)) return -1;
    } else {
        const char *start = s->p;
        while (s->p < s->end && id_char((unsigned char)*s->p)) {
            if (*s->p == '-' && s->p + 1 < s->end && s->p[1] == '-') break;
            ++s->p;
        }
        if (start == s->p || *start == '-' || !copy_text(id, (Span){start, s->p})) return -1;
    }
    for (int i = 0; i < d->box_count; ++i)
        if (!d->boxes[i].note && strcmp(d->boxes[i].id, id) == 0) return i;
    if (d->box_count == CLASS_LIMIT) return -1;
    Box *b = &d->boxes[d->box_count];
    memcpy(b->id, id, strlen(id) + 1);
    return d->box_count++;
}

static bool member(Diagram *d, int box, Span s)
{
    if (d->member_count == MEMBER_LIMIT) return false;
    Member *m = &d->members[d->member_count];
    m->box = box;
    int depth = 0;
    m->kind = FIELD;
    for (const char *p = s.p; p < s.end; ++p) {
        if (*p == '(') { ++depth; m->kind = METHOD; }
        if (*p == ')' && --depth < 0) return false;
        if (*p == '{' || *p == '}' || *p == ';') return false;
    }
    if (depth) return false;
    if (s.end - s.p >= 2 && memcmp(s.p, "<<", 2) == 0) {
        if (s.end - s.p < 5 || memcmp(s.end - 2, ">>", 2) != 0) return false;
        m->kind = STEREOTYPE;
    }
    if (!copy_text(m->text, s)) return false;
    ++d->member_count;
    return true;
}

static bool class_decl(Diagram *d, Span s)
{
    int n = box_id(d, &s);
    if (n < 0) return false;
    Box *b = &d->boxes[n];
    s = trim(s);
    if (take(&s, "[")) {
        if (b->title[0] || !quoted(&s, '"', b->title) || !take(&s, "]")) return false;
        s = trim(s);
    }
    if (s.p == s.end) return true;
    if (s.end - s.p >= 2 && memcmp(s.p, "<<", 2) == 0) return member(d, n, s);
    if (!take(&s, "{") || b->declared) return false;
    b->declared = true;
    s = trim(s);
    if (s.p == s.end) { d->open = n; return true; }
    if (s.end[-1] != '}') return false;
    --s.end;
    s = trim(s);
    return s.p == s.end || member(d, n, s);
}

static void note_breaks(char *text)
{
    Span s = {text, text + strlen(text)};
    while (s.p < s.end) {
        if (take(&s, "<br>") || take(&s, "<br/>") || take(&s, "<br />") ||
            take(&s, "\\n")) *text++ = '\n';
        else *text++ = *s.p++;
    }
    *text = 0;
}

static bool note(Diagram *d, Span s)
{
    int target = -1;
    if (word(&s, "for")) {
        target = box_id(d, &s);
        if (target < 0 || d->edge_count == EDGE_LIMIT) return false;
        s = trim(s);
    }
    if (d->box_count == CLASS_LIMIT) return false;
    Box *b = &d->boxes[d->box_count];
    if (!quoted(&s, '"', b->title) || trim(s).p != s.end) return false;
    b->note = true;
    note_breaks(b->title);
    if (target >= 0)
        d->edges[d->edge_count++] = (Edge){.from = d->box_count, .to = target, .dashed = true};
    ++d->box_count;
    return true;
}

static Marker marker(Span *s, bool left)
{
    if (take(s, left ? "<|" : "|>")) return TRIANGLE;
    if (take(s, left ? "<" : ">")) return ARROW;
    if (take(s, "*")) return SOLID_DIAMOND;
    if (s->p != s->end && *s->p == 'o' &&
        (left || s->p + 1 == s->end || !id_char((unsigned char)s->p[1]))) {
        ++s->p;
        return OPEN_DIAMOND;
    }
    return NONE;
}

static bool relationship(Diagram *d, int from, Span s)
{
    if (d->edge_count == EDGE_LIMIT) return false;
    Edge *e = &d->edges[d->edge_count];
    e->from = from;
    if (s.p != s.end && *s.p == '"' && !quoted(&s, '"', e->count[0])) return false;
    s = trim(s);
    e->ends[0] = marker(&s, true);
    if (!take(&s, "--")) {
        if (!take(&s, "..")) return false;
        e->dashed = true;
    }
    e->ends[1] = marker(&s, false);
    s = trim(s);
    if (s.p != s.end && *s.p == '"' && !quoted(&s, '"', e->count[1])) return false;
    s = trim(s);
    e->to = box_id(d, &s);
    if (e->to < 0) return false;
    s = trim(s);
    if (s.p != s.end) {
        if (!take(&s, ":")) return false;
        s = trim(s);
        if (s.p < s.end && *s.p == '"') {
            if (!quoted(&s, '"', e->label) || trim(s).p != s.end) return false;
        } else if (!copy_text(e->label, s)) return false;
    }
    ++d->edge_count;
    return true;
}

static bool direction(Diagram *d, Span s)
{
    if (s.end - s.p != 2) return false;
    if (take(&s, "TB") || take(&s, "TD")) d->direction = DOWN;
    else if (take(&s, "BT")) d->direction = UP;
    else if (take(&s, "LR")) d->direction = RIGHT;
    else if (take(&s, "RL")) d->direction = LEFT;
    else return false;
    return true;
}

static bool parse(Diagram *d, const char *p, const char *end)
{
    bool header = false;
    d->open = -1;
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        Span s = trim((Span){p, nl ? nl : end});
        p = nl ? nl + 1 : end;
        if (s.p == s.end) continue;
        if (take(&s, "%%")) {
            if (take(&s, "{")) return false;
            continue;
        }
        if (!header) {
            if (!take(&s, "classDiagram") || s.p != s.end) return false;
            header = true;
        } else if (d->open >= 0) {
            if (take(&s, "}")) {
                if (s.p != s.end) return false;
                d->open = -1;
            } else if (!member(d, d->open, s)) return false;
        } else if (word(&s, "class")) {
            if (!class_decl(d, s)) return false;
        } else if (word(&s, "direction")) {
            if (!direction(d, s)) return false;
        } else if (word(&s, "note")) {
            if (!note(d, s)) return false;
        } else {
            int n = box_id(d, &s);
            if (n < 0) return false;
            s = trim(s);
            if (take(&s, ":")) {
                if (!member(d, n, trim(s))) return false;
            } else if (!relationship(d, n, s)) return false;
        }
    }
    return header && d->box_count && d->open < 0;
}

static const char *title(const Box *b) { return b->title[0] ? b->title : b->id; }
static int imax(int a, int b) { return a > b ? a : b; }
static lv_point_t measure(const char *text, const lv_font_t *font)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, INT32_MAX, LV_TEXT_FLAG_EXPAND);
    return size;
}

static Point axis(bool lr, int main, int cross)
{
    return lr ? (Point){main, cross} : (Point){cross, main};
}

static void layout(Diagram *d, const VerseFonts *fonts)
{
    bool lr = d->direction >= RIGHT, reverse = d->direction == UP || d->direction == LEFT;
    int row = lv_font_get_line_height(fonts->caption) + 4;
    int gap = imax(56, 2 * row + 32), cross = 0, pos = PAD;
    for (int i = 0; i < d->edge_count; ++i) {
        Edge *e = &d->edges[i];
        if (e->label[0]) e->label_width = measure(e->label, fonts->caption).x + 6;
        for (int j = 0; j < 2; ++j)
            if (e->count[j][0]) e->count_width[j] = measure(e->count[j], fonts->caption).x + 2;
        if (lr) gap = imax(gap, imax(e->label_width + 16,
                                  e->count_width[0] + e->count_width[1] + 44));
    }
    for (int i = 0; i < d->box_count; ++i) {
        int n = reverse ? d->box_count - i - 1 : i;
        Box *b = &d->boxes[n];
        lv_point_t size = measure(title(b), b->note ? fonts->caption : fonts->bold);
        b->w = imax(96, size.x + (b->note ? 36 : 20));
        b->header = size.y + 12;
        for (int j = 0; j < d->member_count; ++j) {
            Member *m = &d->members[j];
            if (m->box != n) continue;
            b->w = imax(b->w, measure(m->text, fonts->caption).x + 20);
            if (m->kind == FIELD) ++b->fields;
            else if (m->kind == METHOD) ++b->methods;
            else b->header += row;
        }
        b->h = b->header + (b->fields + b->methods) * row;
        b->at = axis(lr, pos, PAD);
        pos += (lr ? b->w : b->h) + gap;
        cross = imax(cross, lr ? b->h : b->w);
    }
    Point bound = axis(lr, pos - gap + PAD, PAD + cross + PAD);
    int lane = PAD + cross + 2 * row + 20;
    for (int i = 0; i < d->edge_count; ++i) {
        Edge *e = &d->edges[i];
        Box *a = &d->boxes[e->from], *b = &d->boxes[e->to];
        int am = lr ? a->at.x : a->at.y, aw = lr ? a->w : a->h;
        int bm = lr ? b->at.x : b->at.y, bw = lr ? b->w : b->h;
        int ac = lr ? a->h : a->w, bc = lr ? b->h : b->w;
        bool direct = e->from - e->to == 1 || e->to - e->from == 1;
        for (int j = 0; j < i && direct; ++j) {
            Edge *p = &d->edges[j];
            direct = !((p->from == e->from && p->to == e->to) ||
                       (p->from == e->to && p->to == e->from));
        }
        if (direct) {
            int mid = PAD + (ac < bc ? ac : bc) / 2;
            e->path[0] = axis(lr, am + (am < bm ? aw : 0), mid);
            e->path[1] = axis(lr, bm + (bm < am ? bw : 0), mid);
            e->points = 2;
        } else {
            am += a == b ? aw / 3 : aw / 4 + i * (aw / 2) / EDGE_LIMIT;
            bm += a == b ? 2 * bw / 3 : bw / 4 + i * (bw / 2) / EDGE_LIMIT;
            e->path[0] = axis(lr, am, PAD + ac);
            e->path[1] = axis(lr, am, lane);
            e->path[2] = axis(lr, bm, lane);
            e->path[3] = axis(lr, bm, PAD + bc);
            e->points = 4;
            if (lr) bound.y = imax(bound.y, lane + PAD);
            else bound.x = imax(bound.x, lane + PAD);
            lane += lr ? row + 6 : 16;
        }
        Point p = e->path[direct ? 0 : 1], q = e->path[direct ? 1 : 2];
        e->text = (Point){p.x == q.x ? p.x + 6 : imax(PAD, (p.x + q.x - e->label_width) / 2),
                          p.y == q.y ? imax(0, p.y - row) : (p.y + q.y - row) / 2};
        if (e->label[0]) bound.x = imax(bound.x, e->text.x + e->label_width + PAD);
        if (!direct && !lr) lane = imax(lane, e->text.x + e->label_width + 4);
        for (int j = 0; j < 2; ++j) {
            if (!e->count_width[j]) continue;
            p = e->path[j ? e->points - 1 : 0];
            q = e->path[j ? e->points - 2 : 1];
            int w = e->count_width[j];
            int x = p.x == q.x ? p.x + 5 : q.x > p.x ? p.x + 18 : p.x - w - 18;
            int y = p.y == q.y ? p.y + 2 : q.y > p.y ? p.y + 13 : p.y - row - 12;
            e->count_at[j] = (Point){imax(0, x), imax(0, y)};
            bound.x = imax(bound.x, x + w + PAD);
            bound.y = imax(bound.y, y + row + PAD);
        }
    }
    d->width = bound.x;
    d->height = bound.y;
}

static bool append(Svg *s, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vsnprintf(s->data + s->used, SVG_LIMIT - s->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= SVG_LIMIT - s->used) return false;
    s->used += (size_t)n;
    return true;
}

static bool draw_marker(Svg *svg, Marker m, Point p, Point q, const VerseTheme *theme)
{
    if (m == NONE) return true;
    int dx = (q.x > p.x) - (q.x < p.x), dy = (q.y > p.y) - (q.y < p.y);
    int x = p.x + 9 * dx, y = p.y + 9 * dy;
    if (m == ARROW)
        return append(svg, "<path d=\"M%d %d L%d %d %d %d\"/>",
                      x + 5 * dy, y - 5 * dx, p.x, p.y, x - 5 * dy, y + 5 * dx);
    if (m == TRIANGLE)
        return append(svg, "<path d=\"M%d %d L%d %d %d %d Z\" fill=\"#%06x\"/>",
                      x + 5 * dy, y - 5 * dx, p.x, p.y, x - 5 * dy, y + 5 * dx,
                      (unsigned)(theme->paper & 0xffffffu));
    unsigned fill = (unsigned)((m == SOLID_DIAMOND ? theme->ink : theme->paper) & 0xffffffu);
    return append(svg, "<path d=\"M%d %d L%d %d %d %d %d %d Z\" fill=\"#%06x\"/>",
                  p.x, p.y, x + 5 * dy, y - 5 * dx, p.x + 18 * dx, p.y + 18 * dy,
                  x - 5 * dy, y + 5 * dx, fill);
}

static bool geometry(Svg *s, const Diagram *d, const VerseTheme *theme)
{
    unsigned ink = (unsigned)(theme->ink & 0xffffffu);
    if (!append(s, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" "
                "viewBox=\"0 0 %d %d\"><g fill=\"none\" stroke=\"#%06x\">",
                d->width, d->height, d->width, d->height, ink)) return false;
    for (int i = 0; i < d->box_count; ++i) {
        const Box *b = &d->boxes[i];
        int x = b->at.x, y = b->at.y, sep = y + b->header;
        unsigned fill = (unsigned)((b->note ? theme->accent_soft : theme->raised) & 0xffffffu);
        if (b->note) {
            if (!append(s, "<path d=\"M%d %d h%d l12 12 v%d h-%d Z M%d %d v12 h12\" "
                        "fill=\"#%06x\"/>", x, y, b->w - 12, b->h - 12, b->w,
                        x + b->w - 12, y, fill)) return false;
        } else if (!append(s, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" "
                           "fill=\"#%06x\"/>", x, y, b->w, b->h, fill)) return false;
        if ((b->fields || b->methods) && !append(s, "<path d=\"M%d %d h%d\"/>", x, sep, b->w))
            return false;
        sep = b->fields && b->methods ? sep + (b->h - b->header) * b->fields /
                                            (b->fields + b->methods) : 0;
        if (sep && !append(s, "<path d=\"M%d %d h%d\"/>", x, sep, b->w)) return false;
    }
    for (int i = 0; i < d->edge_count; ++i) {
        const Edge *e = &d->edges[i];
        const Point *p = e->path;
        if (!append(s, "<path%s d=\"M%d %d L%d %d", e->dashed ? " stroke-dasharray=\"4 3\"" : "",
                    p[0].x, p[0].y, p[1].x, p[1].y)) return false;
        if (e->points == 4 && !append(s, " %d %d %d %d", p[2].x, p[2].y, p[3].x, p[3].y))
            return false;
        int last = e->points - 1;
        if (!append(s, "\"/>") || !draw_marker(s, e->ends[0], p[0], p[1], theme) ||
            !draw_marker(s, e->ends[1], p[last], p[last - 1], theme)) return false;
    }
    return append(s, "</g></svg>");
}

static void labels(lv_obj_t *canvas, const Diagram *d, const VerseTheme *t, const VerseFonts *f)
{
    int row = lv_font_get_line_height(f->caption) + 4;
    for (int i = 0; i < d->box_count; ++i) {
        const Box *b = &d->boxes[i];
        int y = b->at.y + 6, x = b->at.x + 10, w = b->w - (b->note ? 24 : 20);
        verse_mermaid_label(canvas, title(b), x, y, w, b->note ? f->caption : f->bold,
                             b->note ? t->accent_ink : t->ink, LV_TEXT_ALIGN_CENTER);
        int field_y = b->at.y + b->header + 2;
        int baseline[] = {[FIELD] = field_y, [METHOD] = field_y + b->fields * row,
                          [STEREOTYPE] = y + lv_font_get_line_height(f->bold)};
        for (int j = 0; j < d->member_count; ++j) {
            const Member *m = &d->members[j];
            if (m->box != i) continue;
            verse_mermaid_label(canvas, m->text, x, baseline[m->kind], w, f->caption, t->ink,
                                 m->kind == STEREOTYPE ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT);
            baseline[m->kind] += row;
        }
    }
    for (int i = 0; i < d->edge_count; ++i) {
        const Edge *e = &d->edges[i];
        if (e->label[0]) verse_mermaid_label(canvas, e->label, e->text.x, e->text.y,
                                             e->label_width, f->caption, t->ink,
                                             LV_TEXT_ALIGN_LEFT);
        for (int j = 0; j < 2; ++j)
            if (e->count_width[j]) verse_mermaid_label(canvas, e->count[j], e->count_at[j].x,
                                                       e->count_at[j].y, e->count_width[j],
                                                       f->caption, t->muted, LV_TEXT_ALIGN_LEFT);
    }
}

bool verse_mermaid_class(lv_obj_t *parent, const char *first, const char *after,
                         const VerseTheme *theme, const VerseFonts *fonts)
{
    if (!parent || !first || !after || after <= first || !theme || !fonts ||
        !fonts->bold || !fonts->caption || (size_t)(after - first) > SOURCE_LIMIT ||
        memchr(first, 0, (size_t)(after - first))) return false;
    Diagram d = {0};
    if (!parse(&d, first, after)) return false;
    layout(&d, fonts);
    if (d.width > 4095 || d.height > 4095 || d.width * d.height > 2000000) return false;
    Svg svg = {.data = lv_malloc(SVG_LIMIT)};
    if (!svg.data) return false;
    lv_obj_t *canvas = geometry(&svg, &d, theme) ? verse_mermaid_canvas(parent, d.width, d.height)
                                                 : NULL;
    bool ok = canvas && verse_mermaid_svg_render(canvas, svg.data, (uint32_t)d.width,
                                                 (uint32_t)d.height);
    lv_free(svg.data);
    if (!ok) { if (canvas) lv_obj_delete(canvas); return false; }
    /* Text stays in plain LVGL labels, never interpolated into XML. */
    labels(canvas, &d, theme, fonts);
    return true;
}
