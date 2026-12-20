#include "mermaid_er.h"
#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define ENTITY_LIMIT 16
#define ATTRIBUTE_LIMIT 64
#define EDGE_LIMIT 28
#define TEXT_LIMIT 96
#define SOURCE_LIMIT 16384
#define SVG_LIMIT 16384
#define PAD 18

typedef struct { const char *p, *end; } Span;
typedef struct { int x, y; } Point;
typedef enum { DOWN, UP, RIGHT, LEFT } Direction;
typedef enum { ONE, ZERO_ONE, ONE_MANY, ZERO_MANY } Cardinality;
typedef struct { char type[TEXT_LIMIT], name[TEXT_LIMIT], keys[12], comment[TEXT_LIMIT]; } Attr;
typedef struct {
    char id[TEXT_LIMIT], alias[TEXT_LIMIT];
    int first, count, w, h, cols[4];
    bool declared;
    Point at;
} Entity;
typedef struct {
    int from, to;
    Cardinality cards[2];
    bool dashed;
    char label[TEXT_LIMIT];
    Point path[4], text;
    int points, label_width;
} Edge;
typedef struct {
    Entity entities[ENTITY_LIMIT];
    Attr attributes[ATTRIBUTE_LIMIT];
    Edge edges[EDGE_LIMIT];
    int entity_count, attribute_count, edge_count, width, height, header, row;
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

static bool quoted(Span *s, char out[TEXT_LIMIT])
{
    if (!take(s, "\"")) return false;
    const char *end = memchr(s->p, '"', (size_t)(s->end - s->p));
    if (!end || !copy_text(out, (Span){s->p, end})) return false;
    s->p = end + 1;
    return true;
}

static bool alpha(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 128;
}

static bool name_char(unsigned char c)
{
    return alpha(c) || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

static int entity(Diagram *d, Span *s)
{
    char id[TEXT_LIMIT], alias[TEXT_LIMIT] = {0};
    if (s->p != s->end && *s->p == '"') {
        if (!quoted(s, id)) return -1;
    } else {
        const char *start = s->p;
        while (s->p < s->end && name_char((unsigned char)*s->p)) ++s->p;
        if (start == s->p || *start == '-' || !copy_text(id, (Span){start, s->p})) return -1;
    }
    *s = trim(*s);
    if (take(s, "[")) {
        *s = trim(*s);
        if (s->p != s->end && *s->p == '"') {
            if (!quoted(s, alias)) return -1;
            *s = trim(*s);
        } else {
            const char *end = memchr(s->p, ']', (size_t)(s->end - s->p));
            if (!end || !copy_text(alias, trim((Span){s->p, end}))) return -1;
            s->p = end;
        }
        if (!take(s, "]")) return -1;
        *s = trim(*s);
    }
    int i = 0;
    while (i < d->entity_count && strcmp(d->entities[i].id, id) != 0) ++i;
    if (i == d->entity_count) {
        if (i == ENTITY_LIMIT) return -1;
        memcpy(d->entities[i].id, id, strlen(id) + 1);
        ++d->entity_count;
    }
    if (alias[0]) {
        char *name = d->entities[i].alias;
        if (name[0] && strcmp(name, alias) != 0) return -1;
        memcpy(name, alias, strlen(alias) + 1);
    }
    return i;
}

static bool field_token(Span *s, char out[TEXT_LIMIT], bool nullable)
{
    if (s->p == s->end || !alpha((unsigned char)*s->p)) return false;
    const char *start = s->p;
    while (s->p < s->end) {
        unsigned char c = (unsigned char)*s->p;
        if (!name_char(c) && c != '[' && c != ']' && c != '(' && c != ')') break;
        ++s->p;
    }
    if (nullable) (void)take(s, "?");
    return copy_text(out, (Span){start, s->p});
}

static bool attribute(Diagram *d, Entity *owner, Span s)
{
    if (d->attribute_count == ATTRIBUTE_LIMIT) return false;
    Attr *a = &d->attributes[d->attribute_count];
    if (!field_token(&s, a->type, true) || s.p == s.end || !space(*s.p)) return false;
    s = trim(s);
    unsigned keys = take(&s, "*") ? 1u : 0u;
    if (!field_token(&s, a->name, false)) return false;
    s = trim(s);
    if (s.p != s.end && *s.p != '"') {
        do {
            unsigned bit;
            if (take(&s, "PK")) bit = 1;
            else if (take(&s, "FK")) bit = 2;
            else if (take(&s, "UK")) bit = 4;
            else return false;
            if (keys & bit) return false;
            keys |= bit;
            s = trim(s);
            if (!take(&s, ",")) break;
            s = trim(s);
        } while (true);
    }
    static const char *const key_names[] = {
        "", "PK", "FK", "PK, FK", "UK", "PK, UK", "FK, UK", "PK, FK, UK"
    };
    memcpy(a->keys, key_names[keys], strlen(key_names[keys]) + 1);
    if (s.p != s.end && !quoted(&s, a->comment)) return false;
    if (trim(s).p != s.end) return false;
    ++owner->count;
    ++d->attribute_count;
    return true;
}

static bool cardinality(Span *s, bool left, Cardinality *out)
{
    static const char *const symbols[][2] = {{"||", "||"}, {"|o", "o|"},
                                             {"}|", "|{"}, {"}o", "o{"}};
    for (int i = 0; i < 4; ++i) {
        if (!take(s, symbols[i][left ? 0 : 1])) continue;
        *out = (Cardinality)i;
        return true;
    }
    static const struct { const char *text; Cardinality card; } aliases[] = {
        {"one or zero", ZERO_ONE}, {"zero or one", ZERO_ONE}, {"one or more", ONE_MANY},
        {"one or many", ONE_MANY}, {"many(1)", ONE_MANY}, {"1+", ONE_MANY},
        {"zero or more", ZERO_MANY}, {"zero or many", ZERO_MANY}, {"many(0)", ZERO_MANY},
        {"0+", ZERO_MANY}, {"only one", ONE}, {"1", ONE}
    };
    for (size_t i = 0; i < sizeof aliases / sizeof aliases[0]; ++i) {
        if (!word(s, aliases[i].text)) continue;
        *out = aliases[i].card;
        return true;
    }
    return false;
}

static bool relationship(Diagram *d, int from, Span s)
{
    if (d->edge_count == EDGE_LIMIT) return false;
    Edge *e = &d->edges[d->edge_count];
    if (!cardinality(&s, true, &e->cards[0])) return false;
    s = trim(s);
    if (take(&s, "--") || word(&s, "to")) e->dashed = false;
    else if (take(&s, "..") || word(&s, "optionally to")) e->dashed = true;
    else return false;
    s = trim(s);
    if (!cardinality(&s, false, &e->cards[1])) return false;
    s = trim(s);
    e->from = from;
    e->to = entity(d, &s);
    if (e->to < 0 || !take(&s, ":")) return false;
    s = trim(s);
    if (s.p != s.end && *s.p == '"') {
        if (!quoted(&s, e->label) || trim(s).p != s.end) return false;
    } else if (!copy_text(e->label, s)) return false;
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
    Entity *open = NULL;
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
            if (!take(&s, "erDiagram") || s.p != s.end) return false;
            header = true;
        } else if (open) {
            if (take(&s, "}") && s.p == s.end) open = NULL;
            else if (!attribute(d, open, s)) return false;
        } else if (word(&s, "direction")) {
            if (!direction(d, s)) return false;
        } else {
            int i = entity(d, &s);
            if (i < 0) return false;
            if (s.p == s.end) continue;
            if (!take(&s, "{")) {
                if (!relationship(d, i, s)) return false;
                continue;
            }
            Entity *e = &d->entities[i];
            if (e->declared) return false;
            e->declared = true;
            e->first = d->attribute_count;
            s = trim(s);
            if (s.p == s.end) open = e;
            else {
                if (s.end[-1] != '}') return false;
                --s.end;
                s = trim(s);
                if (s.p != s.end && !attribute(d, e, s)) return false;
            }
        }
    }
    return header && d->entity_count && !open;
}

static const char *title(const Entity *e) { return e->alias[0] ? e->alias : e->id; }
static int imax(int a, int b) { return a > b ? a : b; }

static int text_width(const char *text, const lv_font_t *font)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, INT32_MAX, LV_TEXT_FLAG_EXPAND);
    return size.x;
}

static Point axis(bool lr, int main, int cross)
{
    return lr ? (Point){main, cross} : (Point){cross, main};
}

static void fit_entity(Diagram *d, Entity *e, const VerseFonts *f)
{
    for (int i = 0; i < e->count; ++i) {
        const Attr *a = &d->attributes[e->first + i];
        const char *text[] = {a->type, a->name, a->keys, a->comment};
        for (int j = 0; j < 4; ++j)
            if (text[j][0]) e->cols[j] = imax(e->cols[j], text_width(text[j], f->caption) + 14);
    }
    int w = e->cols[0] + e->cols[1] + e->cols[2] + e->cols[3];
    e->w = imax(imax(112, text_width(title(e), f->bold) + 24), w);
    e->h = d->header + e->count * d->row;
}

static void layout(Diagram *d, const VerseFonts *f)
{
    bool lr = d->direction >= RIGHT, reverse = d->direction == UP || d->direction == LEFT;
    int gap = 66, main = PAD, cross = 0;
    d->header = lv_font_get_line_height(f->bold) + 12;
    d->row = lv_font_get_line_height(f->caption) + 8;
    for (int i = 0; i < d->edge_count; ++i) {
        Edge *e = &d->edges[i];
        e->label_width = text_width(e->label, f->caption) + 4;
        if (lr) gap = imax(gap, e->label_width + 12);
    }
    for (int i = 0; i < d->entity_count; ++i) {
        Entity *e = &d->entities[reverse ? d->entity_count - i - 1 : i];
        fit_entity(d, e, f);
        e->at = axis(lr, main, PAD);
        main += (lr ? e->w : e->h) + gap;
        cross = imax(cross, lr ? e->h : e->w);
    }
    Point bound = axis(lr, main - gap + PAD, PAD + cross + PAD);
    int lane = PAD + cross + d->row + 24;
    for (int i = 0; i < d->edge_count; ++i) {
        Edge *e = &d->edges[i];
        const Entity *a = &d->entities[e->from], *b = &d->entities[e->to];
        int am = lr ? a->at.x : a->at.y, aw = lr ? a->w : a->h;
        int bm = lr ? b->at.x : b->at.y, bw = lr ? b->w : b->h;
        int ac = lr ? a->h : a->w, bc = lr ? b->h : b->w;
        int delta = e->from - e->to;
        bool direct = delta == 1 || delta == -1;
        for (int j = 0; j < i && direct; ++j) {
            const Edge *p = &d->edges[j];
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
            lane += lr ? d->row : 16;
        }
        Point p = e->path[direct ? 0 : 1], q = e->path[direct ? 1 : 2];
        e->text = (Point){p.x == q.x ? p.x + 6 : imax(PAD, (p.x + q.x - e->label_width) / 2),
                          p.y == q.y ? imax(0, p.y - d->row) : (p.y + q.y - d->row) / 2};
        bound.x = imax(bound.x, e->text.x + e->label_width + PAD);
        if (!direct && !lr) lane = imax(lane, e->text.x + e->label_width + 4);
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

static bool marker(Svg *s, Cardinality c, Point p, Point q, unsigned paper)
{
    bool many = c == ONE_MANY || c == ZERO_MANY;
    bool optional = c == ZERO_ONE || c == ZERO_MANY;
    int dx = (q.x > p.x) - (q.x < p.x), dy = (q.y > p.y) - (q.y < p.y);
    int x = p.x + 9 * dx, y = p.y + 9 * dy;
    if (many) {
        if (!append(s, "<path d=\"M%d %d L%d %d %d %d\"/>", p.x + 6 * dy, p.y - 6 * dx,
                    x, y, p.x - 6 * dy, p.y + 6 * dx)) return false;
    } else if (!append(s, "<path d=\"M%d %d l%d %d\"/>", x + 6 * dy, y - 6 * dx,
                       -12 * dy, 12 * dx)) return false;
    x += 10 * dx;
    y += 10 * dy;
    if (optional)
        return append(s, "<circle cx=\"%d\" cy=\"%d\" r=\"4\" fill=\"#%06x\"/>", x, y, paper);
    return append(s, "<path d=\"M%d %d l%d %d\"/>", x + 6 * dy, y - 6 * dx, -12 * dy, 12 * dx);
}

static bool geometry(Svg *s, const Diagram *d, const VerseTheme *t)
{
    unsigned ink = (unsigned)(t->ink & 0xffffffu), paper = (unsigned)(t->paper & 0xffffffu);
    if (!append(s, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" "
                "viewBox=\"0 0 %d %d\"><g fill=\"none\" stroke=\"#%06x\">",
                d->width, d->height, d->width, d->height, ink)) return false;
    for (int i = 0; i < d->entity_count; ++i) {
        const Entity *e = &d->entities[i];
        unsigned fill = (unsigned)(t->raised & 0xffffffu);
        if (!append(s, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" "
                    "fill=\"#%06x\"/>", e->at.x, e->at.y, e->w, e->h, fill)) return false;
        if (!e->count) continue;
        int y = e->at.y + d->header;
        if (!append(s, "<path d=\"M%d %d h%d\"/>", e->at.x, y, e->w)) return false;
        for (int j = 1; j < e->count; ++j)
            if (!append(s, "<path d=\"M%d %d h%d\" stroke=\"#%06x\"/>", e->at.x,
                        y + j * d->row, e->w, (unsigned)(t->line & 0xffffffu))) return false;
    }
    for (int i = 0; i < d->edge_count; ++i) {
        const Edge *e = &d->edges[i];
        const Point *p = e->path;
        int last = e->points - 1;
        if (!append(s, "<path%s d=\"M%d %d L%d %d", e->dashed ? " stroke-dasharray=\"4 3\"" : "",
                    p[0].x, p[0].y, p[1].x, p[1].y)) return false;
        if (last == 3 && !append(s, " %d %d %d %d", p[2].x, p[2].y, p[3].x, p[3].y)) return false;
        if (!append(s, "\"/>") || !marker(s, e->cards[0], p[0], p[1], paper) ||
            !marker(s, e->cards[1], p[last], p[last - 1], paper)) return false;
    }
    return append(s, "</g></svg>");
}

static void labels(lv_obj_t *canvas, const Diagram *d, const VerseTheme *t, const VerseFonts *f)
{
    for (int i = 0; i < d->entity_count; ++i) {
        const Entity *e = &d->entities[i];
        verse_mermaid_label(canvas, title(e), e->at.x + 6, e->at.y + 6, e->w - 12,
                             f->bold, t->ink, LV_TEXT_ALIGN_CENTER);
        for (int j = 0; j < e->count; ++j) {
            const Attr *a = &d->attributes[e->first + j];
            const char *text[] = {a->type, a->name, a->keys, a->comment};
            int x = e->at.x + 7, y = e->at.y + d->header + j * d->row + 4;
            for (int k = 0; k < 4; ++k) {
                if (text[k][0]) verse_mermaid_label(canvas, text[k], x, y, e->cols[k] - 8,
                                                     f->caption, k == 3 ? t->muted : t->ink,
                                                     LV_TEXT_ALIGN_LEFT);
                x += e->cols[k];
            }
        }
    }
    for (int i = 0; i < d->edge_count; ++i) {
        const Edge *e = &d->edges[i];
        verse_mermaid_label(canvas, e->label, e->text.x, e->text.y, e->label_width,
                             f->caption, t->ink, LV_TEXT_ALIGN_LEFT);
    }
}

bool verse_mermaid_er(lv_obj_t *parent, const char *first, const char *after,
                      const VerseTheme *theme, const VerseFonts *fonts)
{
    if (!parent || !first || !after || after <= first || !theme || !fonts || !fonts->bold ||
        !fonts->caption || (size_t)(after - first) > SOURCE_LIMIT ||
        memchr(first, 0, (size_t)(after - first))) return false;
    Diagram d = {0};
    if (!parse(&d, first, after)) return false;
    layout(&d, fonts);
    if (d.width > 4095 || d.height > 4095 || d.width * d.height > 2000000) return false;
    Svg svg = {.data = lv_malloc(SVG_LIMIT)};
    if (!svg.data) return false;
    bool built = geometry(&svg, &d, theme);
    lv_obj_t *canvas = built ? verse_mermaid_canvas(parent, d.width, d.height) : NULL;
    bool ok = canvas && verse_mermaid_svg_render(canvas, svg.data, (uint32_t)d.width,
                                                 (uint32_t)d.height);
    lv_free(svg.data);
    if (!ok) { if (canvas) lv_obj_delete(canvas); return false; }
    /* Labels are plain LVGL text and do not enter the SVG. */
    labels(canvas, &d, theme, fonts);
    return true;
}
