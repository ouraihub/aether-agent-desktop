#include "mermaid_timeline.h"

#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define MAX_SOURCE 4096u
#define MAX_PERIODS 40u
#define MAX_EVENTS 64u
#define MAX_SECTIONS 24u
#define MAX_TEXT 120u
#define SVG_SIZE 8192u
#define WIDTH 596
#define PAD 12
#define PERIOD_W 138
#define STEM_X 171
#define EVENT_X 203
#define EVENT_W (WIDTH - EVENT_X - 2 * PAD)

typedef struct Span { const char *p; size_t n; } Span;

typedef struct Period {
    char name[MAX_TEXT];
    unsigned section, first_event, events_n;
    int y, h, section_y, section_h;
} Period;

typedef struct Event {
    char name[MAX_TEXT];
    int y, h;
} Event;

typedef struct Timeline {
    Period periods[MAX_PERIODS];
    Event events[MAX_EVENTS];
    char sections[MAX_SECTIONS][MAX_TEXT], title[MAX_TEXT];
    unsigned periods_n, events_n, sections_n;
    int height;
} Timeline;

static bool space(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static Span trim(Span s)
{
    while (s.n && space(*s.p)) { ++s.p; --s.n; }
    while (s.n && space(s.p[s.n - 1u])) --s.n;
    return s;
}

static bool is(Span s, const char *word)
{
    return s.n == strlen(word) && memcmp(s.p, word, s.n) == 0;
}

static bool keyword(Span s, const char *word, Span *rest)
{
    size_t n = strlen(word);
    if (s.n <= n || !space(s.p[n]) || memcmp(s.p, word, n) != 0) return false;
    *rest = trim((Span){s.p + n, s.n - n});
    return true;
}

static bool copy_label(char dest[MAX_TEXT], Span s)
{
    if (!s.n || s.n >= MAX_TEXT) return false;
    size_t i = 0, used = 0;
    while (i < s.n) {
        if (s.n - i >= 4u && memcmp(s.p + i, "<br>", 4) == 0) {
            dest[used++] = '\n';
            i += 4u;
        } else if (s.n - i >= 5u && memcmp(s.p + i, "<br/>", 5) == 0) {
            dest[used++] = '\n';
            i += 5u;
        } else {
            dest[used++] = s.p[i++];
        }
    }
    dest[used] = '\0';
    return true;
}

static Period *current_period(Timeline *c)
{
    if (!c->periods_n) return NULL;
    Period *p = &c->periods[c->periods_n - 1u];
    return p->section == c->sections_n ? p : NULL;
}

static bool add_period(Timeline *c, Span name)
{
    if (c->periods_n == MAX_PERIODS) return false;
    Period *p = &c->periods[c->periods_n++];
    p->section = c->sections_n;
    p->first_event = c->events_n;
    return copy_label(p->name, name);
}

static bool add_events(Timeline *c, Period *p, Span s)
{
    for (;;) {
        const char *colon = memchr(s.p, ':', s.n);
        size_t n = colon ? (size_t)(colon - s.p) : s.n;
        if (c->events_n == MAX_EVENTS ||
            !copy_label(c->events[c->events_n].name, trim((Span){s.p, n}))) return false;
        ++c->events_n;
        ++p->events_n;
        if (!colon) return true;
        s = (Span){colon + 1, s.n - n - 1u};
    }
}

static bool parse_entry(Timeline *c, Span s)
{
    if (s.n >= 2u && (s.p[0] == '-' || s.p[0] == '*') && space(s.p[1])) {
        Period *p = current_period(c);
        return p && add_events(c, p, (Span){s.p + 1, s.n - 1u});
    }
    const char *colon = memchr(s.p, ':', s.n);
    size_t n = colon ? (size_t)(colon - s.p) : s.n;
    if (n && !add_period(c, trim((Span){s.p, n}))) return false;
    if (!colon) return true;
    Period *p = current_period(c);
    return p && add_events(c, p, (Span){colon + 1, s.n - n - 1u});
}

static bool parse_timeline(Timeline *c, const char *p, const char *after)
{
    bool header = false;
    while (p < after) {
        const char *end = memchr(p, '\n', (size_t)(after - p));
        if (!end) end = after;
        Span s = trim((Span){p, (size_t)(end - p)}), rest;
        p = end < after ? end + 1 : after;
        if (!s.n) continue;
        if (s.n >= 2u && memcmp(s.p, "%%", 2) == 0) {
            if (s.n >= 3u && s.p[2] == '{') return false;
            continue;
        }
        if (!header) {
            if (!is(s, "timeline")) return false;
            header = true;
        } else if (keyword(s, "title", &rest)) {
            if (c->title[0] || !copy_label(c->title, rest)) return false;
        } else if (keyword(s, "section", &rest)) {
            if (c->sections_n == MAX_SECTIONS || (c->sections_n && !current_period(c)) ||
                !copy_label(c->sections[c->sections_n], rest)) return false;
            ++c->sections_n;
        } else if (is(s, "title") || is(s, "section") || is(s, "---") ||
                   (s.n >= 9u && (memcmp(s.p, "accTitle:", 9) == 0 ||
                                   memcmp(s.p, "accDescr:", 9) == 0)) ||
                   keyword(s, "accDescr", &rest) || !parse_entry(c, s)) return false;
    }
    return current_period(c) != NULL;
}

static int text_height(const char *text, const lv_font_t *font, int width)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, width, LV_TEXT_FLAG_NONE);
    return size.y;
}

static bool layout(Timeline *c, const VerseFonts *fonts)
{
    int y = PAD;
    if (c->title[0]) y += text_height(c->title, fonts->bold, WIDTH - 2 * PAD) + 10;
    for (unsigned i = 0; i < c->periods_n; ++i) {
        Period *p = &c->periods[i];
        if (p->section && (!i || p->section != c->periods[i - 1u].section)) {
            p->section_y = y;
            p->section_h = text_height(c->sections[p->section - 1u], fonts->bold,
                                       WIDTH - 4 * PAD) + 12;
            y += p->section_h + 12;
        }
        p->y = y;
        p->h = text_height(p->name, fonts->bold, PERIOD_W);
        if (p->h < 18) p->h = 18;
        int event_y = y;
        for (unsigned j = 0; j < p->events_n; ++j) {
            Event *e = &c->events[p->first_event + j];
            e->y = event_y;
            e->h = text_height(e->name, fonts->body, EVENT_W);
            event_y += e->h + 6;
        }
        y += p->h;
        if (event_y > y) y = event_y;
        y += 16;
    }
    c->height = y;
    return c->height <= 4095;
}

static bool emit(char **p, size_t *left, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(*p, *left, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= *left) return false;
    *p += n;
    *left -= (size_t)n;
    return true;
}

static bool draw(const Timeline *c, const VerseTheme *theme, char *svg)
{
    size_t left = SVG_SIZE;
    const Period *p = &c->periods[0];
    int first_y = p->y + 9;
    int last_y = c->periods[c->periods_n - 1u].y + 9;
    if (!emit(&svg, &left, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" "
              "height=\"%d\" viewBox=\"0 0 %d %d\"><path d=\"M%d %d V%d\" "
              "stroke=\"#%06x\" stroke-width=\"2\"/>", WIDTH, c->height, WIDTH, c->height,
              STEM_X, first_y, last_y, (unsigned)(theme->line & 0xffffffu))) return false;
    for (unsigned i = 0; i < c->periods_n; ++i) {
        p = &c->periods[i];
        if (p->section_h && !emit(&svg, &left, "<rect x=\"%d\" y=\"%d\" width=\"%d\" "
                "height=\"%d\" rx=\"4\" fill=\"#%06x\"/>", PAD, p->section_y, WIDTH - 2 * PAD,
                p->section_h, (unsigned)(theme->accent_soft & 0xffffffu))) return false;
        if (!emit(&svg, &left, "<circle cx=\"%d\" cy=\"%d\" r=\"5\" fill=\"#%06x\"/>",
                  STEM_X, p->y + 9, (unsigned)(theme->accent & 0xffffffu))) return false;
        for (unsigned j = 0; j < p->events_n; ++j) {
            const Event *e = &c->events[p->first_event + j];
            if (!emit(&svg, &left, "<circle cx=\"%d\" cy=\"%d\" r=\"2\" fill=\"#%06x\"/>",
                      EVENT_X - 8, e->y + 9, (unsigned)(theme->muted & 0xffffffu))) return false;
        }
    }
    return emit(&svg, &left, "</svg>");
}

bool verse_mermaid_timeline(lv_obj_t *parent, const char *first, const char *after,
                            const VerseTheme *theme, const VerseFonts *fonts)
{
    if (!parent || !first || !after || after <= first || !theme || !fonts ||
        (size_t)(after - first) > MAX_SOURCE || memchr(first, '\0', (size_t)(after - first)))
        return false;
    Timeline c = {0};
    if (!parse_timeline(&c, first, after) || !layout(&c, fonts)) return false;
    char svg[SVG_SIZE];
    if (!draw(&c, theme, svg)) return false;
    lv_obj_t *canvas = verse_mermaid_canvas(parent, WIDTH, c.height);
    if (!canvas) return false;
    if (!verse_mermaid_svg_render(canvas, svg, WIDTH, (uint32_t)c.height)) {
        lv_obj_delete(canvas);
        return false;
    }
    if (c.title[0]) verse_mermaid_label(canvas, c.title, PAD, PAD, WIDTH - 2 * PAD,
                                       fonts->bold, theme->ink, LV_TEXT_ALIGN_CENTER);
    for (unsigned i = 0; i < c.periods_n; ++i) {
        const Period *p = &c.periods[i];
        if (p->section_h)
            verse_mermaid_label(canvas, c.sections[p->section - 1u], 2 * PAD, p->section_y + 6,
                                WIDTH - 4 * PAD, fonts->bold, theme->ink, LV_TEXT_ALIGN_LEFT);
        verse_mermaid_label(canvas, p->name, PAD, p->y, PERIOD_W,
                            fonts->bold, theme->ink, LV_TEXT_ALIGN_RIGHT);
        for (unsigned j = 0; j < p->events_n; ++j) {
            const Event *e = &c.events[p->first_event + j];
            verse_mermaid_label(canvas, e->name, EVENT_X, e->y, EVENT_W,
                                fonts->body, theme->ink, LV_TEXT_ALIGN_LEFT);
        }
    }
    return true;
}
