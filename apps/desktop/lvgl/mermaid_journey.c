#include "mermaid_journey.h"

#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define MAX_SOURCE 4096u
#define MAX_TASKS 48u
#define MAX_SECTIONS 24u
#define MAX_ACTORS_PER_TASK 16u
#define MAX_TEXT 96u
#define SVG_SIZE 12288u
#define WIDTH 596
#define PAD 12
#define TASK_W 156
#define BAR_X 184
#define BAR_W 139
#define SCORE_X 331
#define SCORE_W 40
#define ACTORS_X 382
#define ACTORS_W (WIDTH - ACTORS_X - PAD)

typedef struct Span { const char *p; size_t n; } Span;

typedef struct Task {
    char name[MAX_TEXT], actors[MAX_TEXT];
    unsigned section, score;
    int y, h, section_y, section_h;
} Task;

typedef struct Journey {
    Task tasks[MAX_TASKS];
    char sections[MAX_SECTIONS][MAX_TEXT], title[MAX_TEXT];
    unsigned tasks_n, sections_n;
    int height, score_h;
} Journey;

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

static bool copy(char dest[MAX_TEXT], Span s)
{
    if (!s.n || s.n >= MAX_TEXT) return false;
    memcpy(dest, s.p, s.n);
    dest[s.n] = '\0';
    return true;
}

static bool parse_actors(char out[MAX_TEXT], Span s)
{
    size_t used = 0;
    for (unsigned count = 0; count < MAX_ACTORS_PER_TASK; ++count) {
        const char *comma = memchr(s.p, ',', s.n);
        size_t n = comma ? (size_t)(comma - s.p) : s.n;
        Span name = trim((Span){s.p, n});
        size_t separator = count ? 2u : 0u;
        if (!name.n || used + separator + name.n >= MAX_TEXT ||
            memchr(name.p, ':', name.n)) return false;
        if (separator) {
            out[used++] = ',';
            out[used++] = ' ';
        }
        memcpy(out + used, name.p, name.n);
        used += name.n;
        if (!comma) {
            out[used] = '\0';
            return true;
        }
        s = (Span){comma + 1, s.n - n - 1u};
    }
    return false;
}

static bool parse_task(Journey *c, Span s)
{
    if (c->tasks_n == MAX_TASKS) return false;
    const char *colon = memchr(s.p, ':', s.n);
    if (!colon) return false;
    size_t n = (size_t)(colon - s.p);
    Task *t = &c->tasks[c->tasks_n];
    if (!copy(t->name, trim((Span){s.p, n}))) return false;
    s = (Span){colon + 1, s.n - n - 1u};
    colon = memchr(s.p, ':', s.n);
    if (!colon) return false;
    n = (size_t)(colon - s.p);
    Span score = trim((Span){s.p, n});
    if (score.n != 1u || score.p[0] < '1' || score.p[0] > '5' ||
        !parse_actors(t->actors, (Span){colon + 1, s.n - n - 1u})) return false;
    t->score = (unsigned)(score.p[0] - '0');
    t->section = c->sections_n;
    ++c->tasks_n;
    return true;
}

static bool parse_journey(Journey *c, const char *p, const char *after)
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
            if (!is(s, "journey")) return false;
            header = true;
        } else if (keyword(s, "title", &rest)) {
            if (c->title[0] || !copy(c->title, rest)) return false;
        } else if (keyword(s, "section", &rest)) {
            if (c->sections_n == MAX_SECTIONS ||
                (c->sections_n && (!c->tasks_n ||
                 c->tasks[c->tasks_n - 1u].section != c->sections_n)) ||
                !copy(c->sections[c->sections_n], rest)) return false;
            ++c->sections_n;
        } else if (!parse_task(c, s)) return false;
    }
    return c->tasks_n && c->tasks[c->tasks_n - 1u].section == c->sections_n;
}

static int text_height(const char *text, const lv_font_t *font, int width)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, width, LV_TEXT_FLAG_NONE);
    return size.y;
}

static bool layout(Journey *c, const VerseFonts *fonts)
{
    int y = PAD;
    if (c->title[0]) y += text_height(c->title, fonts->bold, WIDTH - 2 * PAD) + 10;
    c->score_h = text_height("5/5", fonts->caption, SCORE_W);
    for (unsigned i = 0; i < c->tasks_n; ++i) {
        Task *t = &c->tasks[i];
        if (t->section && (!i || t->section != c->tasks[i - 1u].section)) {
            t->section_y = y;
            t->section_h = text_height(c->sections[t->section - 1u], fonts->bold,
                                       WIDTH - 4 * PAD) + 12;
            y += t->section_h + 8;
        }
        t->y = y;
        int task_h = text_height(t->name, fonts->body, TASK_W);
        int actors_h = text_height(t->actors, fonts->caption, ACTORS_W);
        t->h = task_h > actors_h ? task_h : actors_h;
        if (c->score_h > t->h) t->h = c->score_h;
        if (t->h < 18) t->h = 18;
        y += t->h + 12;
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

static bool draw(const Journey *c, const VerseTheme *theme, char *svg)
{
    size_t left = SVG_SIZE;
    if (!emit(&svg, &left, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" "
              "height=\"%d\" viewBox=\"0 0 %d %d\">", WIDTH, c->height, WIDTH, c->height))
        return false;
    for (unsigned i = 0; i < c->tasks_n; ++i) {
        const Task *t = &c->tasks[i];
        if (t->section_h && !emit(&svg, &left, "<rect x=\"%d\" y=\"%d\" width=\"%d\" "
                "height=\"%d\" rx=\"4\" fill=\"#%06x\"/>", PAD, t->section_y, WIDTH - 2 * PAD,
                t->section_h, (unsigned)(theme->accent_soft & 0xffffffu))) return false;
        int y = t->y + t->h / 2 - 6;
        if (!emit(&svg, &left, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"12\" "
                  "rx=\"6\" fill=\"#%06x\"/><rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"12\" "
                  "rx=\"6\" fill=\"#%06x\"/>", BAR_X, y, BAR_W,
                  (unsigned)(theme->line & 0xffffffu), BAR_X, y, BAR_W * (int)t->score / 5,
                  (unsigned)(theme->accent & 0xffffffu))) return false;
    }
    return emit(&svg, &left, "</svg>");
}

bool verse_mermaid_journey(lv_obj_t *parent, const char *first, const char *after,
                           const VerseTheme *theme, const VerseFonts *fonts)
{
    if (!parent || !first || !after || after <= first || !theme || !fonts ||
        (size_t)(after - first) > MAX_SOURCE || memchr(first, '\0', (size_t)(after - first)))
        return false;
    Journey c = {0};
    if (!parse_journey(&c, first, after) || !layout(&c, fonts)) return false;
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
    for (unsigned i = 0; i < c.tasks_n; ++i) {
        const Task *t = &c.tasks[i];
        char score[] = {(char)('0' + t->score), '/', '5', '\0'};
        if (t->section_h)
            verse_mermaid_label(canvas, c.sections[t->section - 1u], 2 * PAD, t->section_y + 6,
                                WIDTH - 4 * PAD, fonts->bold, theme->ink, LV_TEXT_ALIGN_LEFT);
        verse_mermaid_label(canvas, t->name, PAD, t->y, TASK_W,
                            fonts->body, theme->ink, LV_TEXT_ALIGN_LEFT);
        int score_y = t->y + (t->h - c.score_h) / 2;
        verse_mermaid_label(canvas, score, SCORE_X, score_y, SCORE_W,
                            fonts->caption, theme->ink, LV_TEXT_ALIGN_CENTER);
        verse_mermaid_label(canvas, t->actors, ACTORS_X, t->y, ACTORS_W,
                            fonts->caption, theme->muted, LV_TEXT_ALIGN_LEFT);
    }
    return true;
}
