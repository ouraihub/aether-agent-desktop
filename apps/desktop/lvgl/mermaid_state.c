#include "mermaid_state.h"
#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define STATE_LIMIT 24
#define EDGE_LIMIT 32
#define DEPTH_LIMIT 5
#define TEXT_LIMIT 128
#define SOURCE_LIMIT 16384
#define SVG_LIMIT 16384
#define PAD 16
#define TITLE_PAD 8

typedef struct { const char *p, *end; } Span;
typedef struct { int x, y; } Point;
typedef enum { INHERIT, DOWN, UP, RIGHT, LEFT } Direction;
typedef enum { NORMAL, INITIAL, FINAL, GROUP } Kind;
typedef struct {
    char id[TEXT_LIMIT], label[TEXT_LIMIT];
    int parent;
    Kind kind;
    Direction direction;
    Point at;
    int w, h;
} State;
typedef struct {
    int from, to;
    char label[TEXT_LIMIT];
    Point path[4], text;
    int points, label_width;
} Transition;
typedef struct {
    State states[STATE_LIMIT];
    Transition edges[EDGE_LIMIT];
    int state_count, edge_count, open, depth;
    int title_height, text_height;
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

static bool id_char(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 128 ||
           (c >= '0' && c <= '9') || c == '_' || c == '-';
}

static int state_id(Diagram *d, Span *s, Kind terminal)
{
    char id[TEXT_LIMIT] = {0};
    Kind kind = NORMAL;
    if (terminal != NORMAL && take(s, "[*]")) {
        kind = terminal;
    } else {
        const char *start = s->p;
        while (s->p < s->end && id_char((unsigned char)*s->p)) {
            if (*s->p == '-' && s->p + 1 < s->end && s->p[1] == '-') break;
            ++s->p;
        }
        if (start == s->p || *start == '-' || !copy_text(id, (Span){start, s->p})) return -1;
    }
    for (int i = 1; i < d->state_count; ++i) {
        const State *b = &d->states[i];
        if (b->parent != d->open) continue;
        if (kind == NORMAL ? strcmp(b->id, id) == 0 : b->kind == kind) return i;
    }
    if (d->state_count == STATE_LIMIT) return -1;
    State *b = &d->states[d->state_count];
    b->parent = d->open;
    b->kind = kind;
    memcpy(b->id, id, strlen(id) + 1);
    return d->state_count++;
}

static bool declare(Diagram *d, Span s)
{
    char name[TEXT_LIMIT] = {0};
    if (s.p != s.end && *s.p == '"') {
        if (!quoted(&s, name)) return false;
        s = trim(s);
        if (!word(&s, "as")) return false;
    }
    int n = state_id(d, &s, NORMAL);
    if (n < 0) return false;
    State *b = &d->states[n];
    if (name[0]) {
        if (b->label[0]) return false;
        memcpy(b->label, name, strlen(name) + 1);
    }
    s = trim(s);
    if (s.p == s.end) return true;
    if (b->kind == GROUP || !take(&s, "{")) return false;
    b->kind = GROUP;
    s = trim(s);
    if (take(&s, "}") && s.p == s.end) return true;
    if (s.p != s.end || d->depth == DEPTH_LIMIT) return false;
    ++d->depth;
    d->open = n;
    return true;
}

static bool transition_or_state(Diagram *d, Span s)
{
    int from = state_id(d, &s, INITIAL);
    if (from < 0) return false;
    s = trim(s);
    if (!take(&s, "-->")) {
        State *b = &d->states[from];
        if (b->kind == INITIAL) return false;
        if (s.p == s.end) return true;
        return !b->label[0] && take(&s, ":") && copy_text(b->label, trim(s));
    }
    if (d->edge_count == EDGE_LIMIT) return false;
    s = trim(s);
    int to = state_id(d, &s, FINAL);
    if (to < 0) return false;
    Transition *e = &d->edges[d->edge_count];
    e->from = from;
    e->to = to;
    s = trim(s);
    if (s.p != s.end) {
        if (!take(&s, ":")) return false;
        s = trim(s);
        if (s.p < s.end && *s.p == '"') {
            if (!quoted(&s, e->label) || trim(s).p != s.end) return false;
        } else if (!copy_text(e->label, s)) return false;
    }
    ++d->edge_count;
    return true;
}

static bool direction(State *b, Span s)
{
    if (s.end - s.p != 2) return false;
    if (take(&s, "TB") || take(&s, "TD")) b->direction = DOWN;
    else if (take(&s, "BT")) b->direction = UP;
    else if (take(&s, "LR")) b->direction = RIGHT;
    else if (take(&s, "RL")) b->direction = LEFT;
    else return false;
    return true;
}

static bool parse(Diagram *d, const char *p, const char *end)
{
    bool header = false;
    d->state_count = 1;
    d->states[0].direction = DOWN;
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
            if (!take(&s, "stateDiagram")) return false;
            (void)take(&s, "-v2");
            if (s.p != s.end) return false;
            header = true;
        } else if (take(&s, "}")) {
            if (!d->open || s.p != s.end) return false;
            d->open = d->states[d->open].parent;
            --d->depth;
        } else if (word(&s, "direction")) {
            if (!direction(&d->states[d->open], s)) return false;
        } else if (word(&s, "state")) {
            if (!declare(d, s)) return false;
        } else if (!transition_or_state(d, s)) return false;
    }
    return header && d->state_count > 1 && !d->open;
}

static const char *title(const State *b) { return b->label[0] ? b->label : b->id; }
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

static Point add(Point a, Point b) { return (Point){a.x + b.x, a.y + b.y}; }

static void route(Transition *e, const State *a, const State *b, bool lr,
                  bool direct, int lane, int text_height, int index)
{
    int am = lr ? a->at.x : a->at.y, aw = lr ? a->w : a->h;
    int bm = lr ? b->at.x : b->at.y, bw = lr ? b->w : b->h;
    int ac = lr ? a->at.y : a->at.x, ah = lr ? a->h : a->w;
    int bc = lr ? b->at.y : b->at.x, bh = lr ? b->h : b->w;
    if (direct) {
        e->points = 2;
        e->path[0] = axis(lr, am + (am < bm ? aw : 0), ac + ah / 2);
        e->path[1] = axis(lr, bm + (bm < am ? bw : 0), bc + bh / 2);
    } else {
        e->points = 4;
        am += a->kind == INITIAL ? aw / 2 : a == b ? aw / 3 :
              aw / 4 + index * (aw / 2) / EDGE_LIMIT;
        bm += b->kind == FINAL ? bw / 2 : a == b ? 2 * bw / 3 :
              bw / 4 + index * (bw / 2) / EDGE_LIMIT;
        e->path[0] = axis(lr, am, ac + ah);
        e->path[1] = axis(lr, am, lane);
        e->path[2] = axis(lr, bm, lane);
        e->path[3] = axis(lr, bm, bc + bh);
    }
    Point p = e->path[direct ? 0 : 1], q = e->path[direct ? 1 : 2];
    e->text = (Point){p.x == q.x ? p.x + 6 : imax(PAD, (p.x + q.x - e->label_width) / 2),
                      imax(0, p.y == q.y ? p.y - text_height : (p.y + q.y - text_height) / 2)};
}

static void visit(const Diagram *d, int state, int order[STATE_LIMIT], int *count,
                  bool seen[STATE_LIMIT])
{
    if (seen[state]) return;
    seen[state] = true;
    order[(*count)++] = state;
    for (int i = 0; i < d->edge_count; ++i)
        if (d->edges[i].from == state) visit(d, d->edges[i].to, order, count, seen);
}

static int state_order(const Diagram *d, int parent, int order[STATE_LIMIT])
{
    bool seen[STATE_LIMIT] = {0}, incoming[STATE_LIMIT] = {0};
    int first = 0, last = 0, count = 0;
    for (int i = 1; i < d->state_count; ++i) {
        const State *b = &d->states[i];
        if (b->parent != parent) continue;
        if (b->kind == INITIAL) first = i;
        if (b->kind == FINAL) last = i;
    }
    for (int i = 0; i < d->edge_count; ++i)
        if (d->edges[i].from != d->edges[i].to) incoming[d->edges[i].to] = true;
    if (last) seen[last] = true;
    if (first) visit(d, first, order, &count, seen);
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 1; i < d->state_count; ++i)
            if (d->states[i].parent == parent && (pass || !incoming[i]))
                visit(d, i, order, &count, seen);
    if (last) order[count++] = last;
    return count;
}

static void size_group(Diagram *d, int parent, Direction inherited, const VerseFonts *f)
{
    State *group = &d->states[parent];
    Direction dir = group->direction == INHERIT ? inherited : group->direction;
    bool lr = dir >= RIGHT, reverse = dir == UP || dir == LEFT;
    int order[STATE_LIMIT], slots[STATE_LIMIT];
    int count = state_order(d, parent, order);
    int row = d->text_height + 6, gap = imax(40, 2 * row), labels = 0;
    for (int i = 0; i < count; ++i) {
        int n = order[i];
        State *b = &d->states[n];
        if (b->kind == GROUP) size_group(d, n, dir, f);
        else if (b->kind == NORMAL) {
            b->w = imax(80, text_width(title(b), f->body) + 2 * PAD);
            b->h = lv_font_get_line_height(f->body) + 2 * TITLE_PAD;
        } else b->w = b->h = 20;
    }
    for (int i = 0; i < d->edge_count; ++i) {
        Transition *e = &d->edges[i];
        if (d->states[e->from].parent != parent) continue;
        e->label_width = e->label[0] ? text_width(e->label, f->caption) + 4 : 0;
        labels = imax(labels, e->label_width);
        if (lr) gap = imax(gap, e->label_width + 16);
    }
    int top = PAD + (parent ? d->title_height : 0);
    int main = lr ? PAD : top, cross = lr ? top : PAD;
    int max_cross = 0;
    for (int i = 0; i < count; ++i) {
        State *b = &d->states[order[i]];
        max_cross = imax(max_cross, lr ? b->h : b->w);
    }
    for (int i = 0; i < count; ++i) {
        int n = order[reverse ? count - i - 1 : i];
        State *b = &d->states[n];
        slots[n] = i;
        b->at = axis(lr, main, cross + (max_cross - (lr ? b->h : b->w)) / 2);
        main += (lr ? b->w : b->h) + gap;
    }
    int lane = cross + max_cross + d->text_height + 10;
    int need_cross = cross + max_cross + PAD;
    for (int i = 0; i < d->edge_count; ++i) {
        Transition *e = &d->edges[i];
        State *a = &d->states[e->from], *b = &d->states[e->to];
        if (a->parent != parent) continue;
        int delta = slots[e->from] - slots[e->to];
        bool direct = delta == 1 || delta == -1;
        for (int j = 0; j < i && direct; ++j) {
            Transition *p = &d->edges[j];
            direct = !((p->from == e->from && p->to == e->to) ||
                       (p->from == e->to && p->to == e->from));
        }
        route(e, a, b, lr, direct, lane, d->text_height, i);
        if (!direct) {
            need_cross = imax(need_cross, lane + PAD);
            lane += lr ? row : 16;
            if (!lr) lane = imax(lane, e->text.x + e->label_width + 4);
        }
        if (!e->label_width) continue;
        if (lr) main = imax(main, e->text.x + e->label_width + gap);
        else need_cross = imax(need_cross, e->text.x + e->label_width + PAD);
    }
    Point size = axis(lr, count ? main - gap + PAD : top + PAD, need_cross);
    group->w = imax(imax(size.x, labels + 2 * PAD),
                   parent ? text_width(title(group), f->bold) + 2 * PAD : 0);
    group->h = imax(size.y, top + PAD);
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

static bool geometry(Svg *s, const Diagram *d, int parent, Point at, const VerseTheme *theme)
{
    unsigned ink = (unsigned)(theme->ink & 0xffffffu);
    for (int i = 1; i < d->state_count; ++i) {
        const State *b = &d->states[i];
        if (b->parent != parent) continue;
        Point p = add(at, b->at);
        if (b->kind == INITIAL || b->kind == FINAL) {
            int x = p.x + b->w / 2, y = p.y + b->h / 2;
            if (b->kind == FINAL && !append(s, "<circle cx=\"%d\" cy=\"%d\" r=\"10\"/>", x, y))
                return false;
            if (!append(s, "<circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"#%06x\"/>",
                        x, y, b->kind == INITIAL ? 10 : 6, ink)) return false;
            continue;
        }
        unsigned fill = (unsigned)((b->kind == GROUP ? theme->paper : theme->raised) & 0xffffffu);
        if (!append(s, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" "
                    "rx=\"7\" fill=\"#%06x\"/>", p.x, p.y, b->w, b->h, fill)) return false;
        if (b->kind == GROUP &&
            (!append(s, "<path d=\"M%d %d h%d\"/>", p.x, p.y + d->title_height, b->w) ||
             !geometry(s, d, i, p, theme))) return false;
    }
    for (int i = 0; i < d->edge_count; ++i) {
        const Transition *e = &d->edges[i];
        if (d->states[e->from].parent != parent) continue;
        Point start = add(at, e->path[0]);
        if (!append(s, "<path d=\"M%d %d L", start.x, start.y)) return false;
        for (int j = 1; j < e->points; ++j)
            if (!append(s, "%d %d ", at.x + e->path[j].x, at.y + e->path[j].y)) return false;
        Point p = add(at, e->path[e->points - 1]), q = add(at, e->path[e->points - 2]);
        int dx = (q.x > p.x) - (q.x < p.x), dy = (q.y > p.y) - (q.y < p.y);
        if (!append(s, "M%d %d L%d %d %d %d\"/>", p.x + 8 * dx + 4 * dy,
                    p.y + 8 * dy - 4 * dx, p.x, p.y,
                    p.x + 8 * dx - 4 * dy, p.y + 8 * dy + 4 * dx)) return false;
    }
    return true;
}

static void labels(lv_obj_t *canvas, const Diagram *d, const VerseTheme *t, const VerseFonts *f)
{
    Point pos[STATE_LIMIT] = {0};
    for (int i = 1; i < d->state_count; ++i) {
        const State *b = &d->states[i];
        pos[i] = add(pos[b->parent], b->at);
        if (b->kind == INITIAL || b->kind == FINAL) continue;
        verse_mermaid_label(canvas, title(b), pos[i].x + TITLE_PAD, pos[i].y + TITLE_PAD,
                             b->w - 2 * TITLE_PAD, b->kind == GROUP ? f->bold : f->body,
                             t->ink, LV_TEXT_ALIGN_CENTER);
    }
    for (int i = 0; i < d->edge_count; ++i) {
        const Transition *e = &d->edges[i];
        if (!e->label[0]) continue;
        Point p = add(pos[d->states[e->from].parent], e->text);
        verse_mermaid_label(canvas, e->label, p.x, p.y, e->label_width, f->caption, t->ink,
                             LV_TEXT_ALIGN_LEFT);
    }
}

bool verse_mermaid_state(lv_obj_t *parent, const char *first, const char *after,
                         const VerseTheme *theme, const VerseFonts *fonts)
{
    if (!parent || !first || !after || after <= first || !theme || !fonts || !fonts->body ||
        !fonts->bold || !fonts->caption || (size_t)(after - first) > SOURCE_LIMIT ||
        memchr(first, 0, (size_t)(after - first))) return false;
    Diagram d = {0};
    if (!parse(&d, first, after)) return false;
    d.title_height = lv_font_get_line_height(fonts->bold) + 2 * TITLE_PAD;
    d.text_height = lv_font_get_line_height(fonts->caption);
    size_group(&d, 0, DOWN, fonts);
    if (d.states[0].w > 4095 || d.states[0].h > 4095 ||
        d.states[0].w * d.states[0].h > 2000000) return false;
    Svg svg = {.data = lv_malloc(SVG_LIMIT)};
    if (!svg.data) return false;
    int w = d.states[0].w, h = d.states[0].h;
    bool built = append(&svg, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" "
                        "height=\"%d\" viewBox=\"0 0 %d %d\"><g fill=\"none\" stroke=\"#%06x\">",
                        w, h, w, h, (unsigned)(theme->ink & 0xffffffu)) &&
                 geometry(&svg, &d, 0, (Point){0, 0}, theme) && append(&svg, "</g></svg>");
    lv_obj_t *canvas = built ? verse_mermaid_canvas(parent, w, h) : NULL;
    bool ok = canvas && verse_mermaid_svg_render(canvas, svg.data, (uint32_t)w, (uint32_t)h);
    lv_free(svg.data);
    if (!ok) { if (canvas) lv_obj_delete(canvas); return false; }
    /* Keep text out of XML; the LVGL SVG backend has no text support here. */
    labels(canvas, &d, theme, fonts);
    return true;
}
