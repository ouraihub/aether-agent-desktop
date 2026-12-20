#include "mermaid_gantt.h"

#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define MAX_SOURCE 4096u
#define MAX_TASKS 48u
#define MAX_SECTIONS 24u
#define MAX_TEXT 96u
#define SVG_SIZE 8192u
#define WIDTH 660
#define AXIS_X 190
#define AXIS_W 406
#define LABEL_W (AXIS_X - 28)
#define DAY INT64_C(1440)

typedef struct Span { const char *p; size_t n; } Span;
typedef struct Date { int y, m, d, h, min; } Date;
typedef struct Tick { int x, height; char text[48]; } Tick;
enum { ACTIVE = 1, DONE = 2, CRIT = 4, MILESTONE = 8 };

typedef struct Task {
    char name[MAX_TEXT];
    Span id, from, to;
    uint64_t deps;
    int64_t start, end, duration;
    int y, h, section_y;
    unsigned section, flags;
    bool absolute_start, absolute_end, ready;
} Task;

typedef struct Chart {
    Task tasks[MAX_TASKS];
    char sections[MAX_SECTIONS][MAX_TEXT], title[MAX_TEXT], axis[24];
    const char *format;
    Tick ticks[6];
    unsigned tasks_n, sections_n, ticks_n;
    int axis_y, height;
    int64_t first, span;
} Chart;

static bool space(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static bool digit(char c) { return c >= '0' && c <= '9'; }

static Span trim(Span s)
{
    while (s.n && space(*s.p)) { ++s.p; --s.n; }
    while (s.n && space(s.p[s.n - 1u])) --s.n;
    return s;
}

static Span drop(Span s, size_t n) { return (Span){s.p + n, s.n - n}; }

static bool is(Span s, const char *word)
{
    return s.n == strlen(word) && memcmp(s.p, word, s.n) == 0;
}

static bool keyword(Span s, const char *word)
{
    size_t n = strlen(word);
    return s.n > n && space(s.p[n]) && memcmp(s.p, word, n) == 0;
}

static bool copy(char *dest, size_t cap, Span s)
{
    s = trim(s);
    if (!s.n || s.n >= cap) return false;
    memcpy(dest, s.p, s.n);
    dest[s.n] = '\0';
    return true;
}

static int days_before_year(int y)
{
    int prev = y - 1;
    return 365 * prev + prev / 4 - prev / 100 + prev / 400;
}

static int month_days(int y, int m)
{
    static const int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    return lengths[m - 1] + (m == 2 && leap ? 1 : 0);
}

static const char *date_format(Span s)
{
    static const char *const formats[] = {
        "YYYY-MM-DD", "YYYY-M-D", "YYYY/MM/DD", "YYYY/M/D", "YYYY-MM", "YYYY",
        "DD-MM-YYYY", "DD/MM/YYYY", "MM-DD-YYYY", "MM/DD/YYYY",
        "YYYY-MM-DD HH:mm", "HH:mm"
    };
    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); ++i)
        if (is(s, formats[i])) return formats[i];
    return NULL;
}

static bool date_value(Span s, const char *fmt, int64_t *value)
{
    Date d = {1, 1, 1, 0, 0};
    for (; *fmt; ++fmt) {
        int *field;
        switch (*fmt) {
        case 'Y': field = &d.y; break;
        case 'M': field = &d.m; break;
        case 'D': field = &d.d; break;
        case 'H': field = &d.h; break;
        case 'm': field = &d.min; break;
        default:
            if (!s.n || *s.p != *fmt) return false;
            s = drop(s, 1);
            continue;
        }
        unsigned width = 1;
        while (fmt[0] == fmt[1]) { ++width; ++fmt; }
        if (width == 1u && s.n > 1u && digit(s.p[1])) width = 2;
        if (s.n < width) return false;
        *field = 0;
        for (unsigned i = 0; i < width; ++i) {
            if (!digit(s.p[i])) return false;
            *field = *field * 10 + s.p[i] - '0';
        }
        s = drop(s, width);
    }
    if (s.n || !d.y || d.m < 1 || d.m > 12 || d.d < 1 ||
        d.d > month_days(d.y, d.m) || d.h > 23 || d.min > 59) return false;
    int days = days_before_year(d.y) + d.d - 1;
    for (int m = 1; m < d.m; ++m) days += month_days(d.y, m);
    *value = (int64_t)days * DAY + d.h * 60 + d.min;
    return true;
}

static bool duration_value(Span s, int64_t *value)
{
    if (s.n < 2u || !digit(*s.p)) return false;
    int64_t unit;
    switch (s.p[s.n - 1u]) {
    case 'm': unit = 1; break;
    case 'h': unit = 60; break;
    case 'd': unit = DAY; break;
    case 'w': unit = 7 * DAY; break;
    default: return false;
    }
    int64_t whole = 0, frac = 0, div = 1;
    size_t i = 0, end = s.n - 1u;
    while (i < end && digit(s.p[i])) {
        whole = whole * 10 + s.p[i++] - '0';
        if (whole > 100000) return false;
    }
    if (i < end) {
        if (s.p[i++] != '.' || i == end) return false;
        while (i < end && digit(s.p[i])) {
            if (div == 100000) return false;
            div *= 10;
            frac = frac * 10 + s.p[i++] - '0';
        }
    }
    if (i != end || (frac * unit) % div != 0) return false;
    *value = whole * unit + frac * unit / div;
    return true;
}

static bool valid_id(Span s)
{
    if (!s.n || s.n > 31u) return false;
    for (size_t i = 0; i < s.n; ++i) {
        char c = s.p[i];
        if (!digit(c) && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            c != '_' && c != '-' && c != '.') return false;
    }
    return true;
}

static int task_id(const Chart *c, Span id)
{
    for (unsigned i = 0; i < c->tasks_n; ++i)
        if (id.n == c->tasks[i].id.n && memcmp(id.p, c->tasks[i].id.p, id.n) == 0)
            return (int)i;
    return -1;
}

static bool parse_task(Chart *c, Span s)
{
    const char *colon = memchr(s.p, ':', s.n);
    if (!colon || c->tasks_n == MAX_TASKS) return false;
    Task *t = &c->tasks[c->tasks_n];
    if (!copy(t->name, sizeof(t->name), (Span){s.p, (size_t)(colon - s.p)})) return false;
    s = drop(s, (size_t)(colon - s.p) + 1u);
    Span fields[3];
    unsigned count = 0;
    for (;;) {
        const char *comma = memchr(s.p, ',', s.n);
        size_t n = comma ? (size_t)(comma - s.p) : s.n;
        Span f = trim((Span){s.p, n});
        if (!f.n) return false;
        unsigned flag = is(f, "active") ? ACTIVE : is(f, "done") ? DONE :
                        is(f, "crit") ? CRIT : is(f, "milestone") ? MILESTONE : 0u;
        if (!count && flag) {
            if (t->flags & flag) return false;
            t->flags |= flag;
        } else {
            if (count == 3u || flag) return false;
            fields[count++] = f;
        }
        if (!comma) break;
        s = drop(s, n + 1u);
    }
    if (!count || ((t->flags & ACTIVE) && (t->flags & DONE))) return false;
    if (count == 3u) {
        if (!valid_id(fields[0]) || task_id(c, fields[0]) >= 0) return false;
        t->id = fields[0];
    }
    if (count >= 2u) t->from = fields[count - 2u];
    t->to = fields[count - 1u];
    t->section = c->sections_n;
    ++c->tasks_n;
    return true;
}

static bool parse_chart(Chart *c, const char *p, const char *after)
{
    bool header = false;
    const char *format = NULL;
    while (p < after) {
        const char *end = memchr(p, '\n', (size_t)(after - p));
        if (!end) end = after;
        Span s = trim((Span){p, (size_t)(end - p)});
        p = end < after ? end + 1 : after;
        if (!s.n) continue;
        if (s.n >= 2u && memcmp(s.p, "%%", 2) == 0) {
            if (s.n >= 3u && s.p[2] == '{') return false;
            continue;
        }
        if (!header) {
            if (!is(s, "gantt")) return false;
            header = true;
        } else if (keyword(s, "title")) {
            if (c->title[0] || !copy(c->title, sizeof(c->title), drop(s, 5))) return false;
        } else if (keyword(s, "section")) {
            if (c->sections_n == MAX_SECTIONS ||
                (c->sections_n && (!c->tasks_n ||
                 c->tasks[c->tasks_n - 1u].section != c->sections_n)) ||
                !copy(c->sections[c->sections_n], MAX_TEXT, drop(s, 7))) return false;
            ++c->sections_n;
        } else if (keyword(s, "dateFormat")) {
            if (format) return false;
            format = date_format(trim(drop(s, 10)));
            if (!format) return false;
        } else if (keyword(s, "axisFormat")) {
            if (c->axis[0] || !copy(c->axis, sizeof(c->axis), drop(s, 10))) return false;
        } else if (!parse_task(c, s)) return false;
    }
    c->format = format ? format : "YYYY-MM-DD";
    return c->tasks_n && c->tasks[c->tasks_n - 1u].section == c->sections_n;
}

static bool bind_task(Chart *c, unsigned index)
{
    Task *t = &c->tasks[index];
    Span f = t->from;
    if (!f.n) {
        if (index) t->deps = UINT64_C(1) << (index - 1u);
    } else if (keyword(f, "after")) {
        f = trim(drop(f, 5));
        while (f.n) {
            size_t n = 0;
            while (n < f.n && !space(f.p[n])) ++n;
            int dep = task_id(c, (Span){f.p, n});
            if (dep < 0 || (unsigned)dep == index) return false;
            t->deps |= UINT64_C(1) << (unsigned)dep;
            f = trim(drop(f, n));
        }
    } else {
        if (!date_value(f, c->format, &t->start)) return false;
        t->absolute_start = true;
    }
    t->absolute_end = date_value(t->to, c->format, &t->end);
    return t->absolute_end || duration_value(t->to, &t->duration);
}

static bool schedule(Chart *c, bool *dated)
{
    int64_t limit = (int64_t)days_before_year(10000) * DAY;
    int64_t anchor = limit, last = 0;
    c->first = limit;
    for (unsigned i = 0; i < c->tasks_n; ++i) {
        if (!bind_task(c, i)) return false;
        const Task *t = &c->tasks[i];
        if (t->absolute_start && t->start < anchor) anchor = t->start;
        if (t->absolute_end && t->end < anchor) anchor = t->end;
    }
    *dated = anchor != limit || c->axis[0];
    if (anchor == limit) anchor = 0;
    uint64_t ready = 0;
    unsigned remaining = c->tasks_n;
    while (remaining) {
        unsigned before = remaining;
        for (unsigned i = 0; i < c->tasks_n; ++i) {
            Task *t = &c->tasks[i];
            if (t->ready || (t->deps & ~ready)) continue;
            if (!t->absolute_start) t->start = anchor;
            if (t->deps) {
                for (unsigned j = 0; j < c->tasks_n; ++j)
                    if ((t->deps & (UINT64_C(1) << j)) && c->tasks[j].end > t->start)
                        t->start = c->tasks[j].end;
            }
            if (!t->absolute_end) t->end = t->start + t->duration;
            if (t->end >= limit || t->end < t->start ||
                (t->end == t->start && !(t->flags & MILESTONE))) return false;
            if (t->start < c->first) c->first = t->start;
            if (t->end > last) last = t->end;
            t->ready = true;
            ready |= UINT64_C(1) << i;
            --remaining;
        }
        if (before == remaining) return false;
    }
    c->span = last - c->first;
    return true;
}

static bool format_tick(char out[48], const char *fmt, int64_t value)
{
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int day = (int)(value / DAY), lo = 1, hi = 10000, m = 1;
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (day < days_before_year(mid)) hi = mid; else lo = mid;
    }
    int d = day - days_before_year(lo);
    while (d >= month_days(lo, m)) d -= month_days(lo, m++);
    size_t n = 0;
    for (; *fmt; ++fmt) {
        if (n == 47u) return false;
        if (*fmt != '%') { out[n++] = *fmt; continue; }
        int number, width = 2;
        switch (*++fmt) {
        case '%': out[n++] = '%'; continue;
        case 'b':
            if (n + 3u > 47u) return false;
            memcpy(out + n, months[m - 1], 3);
            n += 3u;
            continue;
        case 'Y': number = lo; width = 4; break;
        case 'y': number = lo % 100; break;
        case 'm': number = m; break;
        case 'd': number = d + 1; break;
        case 'H': number = (int)(value % DAY) / 60; break;
        case 'M': number = (int)(value % 60); break;
        default: return false;
        }
        int used = snprintf(out + n, 48u - n, "%0*d", width, number);
        if (used < 0 || (size_t)used >= 48u - n) return false;
        n += (size_t)used;
    }
    out[n] = '\0';
    return true;
}

static int x_at(const Chart *c, int64_t instant)
{
    return AXIS_X + (c->span ? (int)((instant - c->first) * AXIS_W / c->span) : AXIS_W / 2);
}

static int text_height(const char *s, const lv_font_t *font, int width)
{
    lv_point_t size;
    lv_text_get_size(&size, s, font, 0, 0, width, LV_TEXT_FLAG_NONE);
    return size.y;
}

static bool layout(Chart *c, const VerseFonts *fonts, bool dated)
{
    int y = 10;
    if (c->title[0]) y += text_height(c->title, fonts->bold, WIDTH - 24) + 8;
    int axis_h = 0;
    int64_t unit = c->first % DAY == 0 && c->span % DAY == 0 ? DAY : 1;
    int64_t extent = c->span / unit, step = extent ? (extent + 4) / 5 : 1;
    c->ticks_n = (unsigned)(extent / step) + 1u;
    const char *fmt = c->axis[0] ? c->axis : strcmp(c->format, "HH:mm") == 0 ? "%H:%M" :
                      unit == DAY ? "%Y-%m-%d" : "%m-%d %H:%M";
    for (unsigned i = 0; i < c->ticks_n; ++i) {
        Tick *tick = &c->ticks[i];
        int64_t offset = i * step * unit;
        tick->x = x_at(c, c->first + offset);
        if (dated) {
            if (!format_tick(tick->text, fmt, c->first + offset)) return false;
        } else if (unit == DAY) {
            (void)snprintf(tick->text, sizeof(tick->text), "%dd", (int)(offset / DAY));
        } else {
            (void)snprintf(tick->text, sizeof(tick->text), "%dh %dm",
                           (int)(offset / 60), (int)(offset % 60));
        }
        tick->height = text_height(tick->text, fonts->caption, 78);
        if (tick->height > axis_h) axis_h = tick->height;
    }
    c->axis_y = y + axis_h + 5;
    y = c->axis_y + 8;
    for (unsigned i = 0; i < c->tasks_n; ++i) {
        Task *t = &c->tasks[i];
        if (t->section && (!i || t->section != c->tasks[i - 1u].section)) {
            t->section_y = y;
            y += text_height(c->sections[t->section - 1u], fonts->bold, WIDTH - 24) + 6;
        }
        t->y = y;
        int h = text_height(t->name, fonts->caption, LABEL_W);
        t->h = h > 18 ? h : 18;
        y += t->h + 8;
    }
    c->height = y + 6;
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

static bool draw(const Chart *c, const VerseTheme *t, char *svg)
{
    size_t left = SVG_SIZE;
    if (!emit(&svg, &left, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" "
              "height=\"%d\" viewBox=\"0 0 %d %d\"><g fill=\"none\" stroke=\"#%06x\">",
              WIDTH, c->height, WIDTH, c->height, (unsigned)(t->line & 0xffffffu))) return false;
    if (!emit(&svg, &left, "<path d=\"M%d %d H%d\"/>", AXIS_X, c->axis_y, AXIS_X + AXIS_W))
        return false;
    for (unsigned i = 0; i < c->ticks_n; ++i)
        if (!emit(&svg, &left, "<path d=\"M%d %d V%d\"/>", c->ticks[i].x,
                  c->axis_y, c->height - 8)) return false;
    if (!emit(&svg, &left, "</g>")) return false;
    for (unsigned i = 0; i < c->tasks_n; ++i) {
        const Task *task = &c->tasks[i];
        int y = task->y + task->h / 2, x = x_at(c, task->start);
        uint32_t fill = task->flags & DONE ? t->muted :
                        task->flags & ACTIVE ? t->accent : t->accent_soft;
        uint32_t edge = task->flags & CRIT ? t->seal : t->accent;
        if (task->flags & MILESTONE) {
            x = x_at(c, task->start + (task->end - task->start) / 2);
            if (!emit(&svg, &left, "<path d=\"M%d %d l8 8 -8 8 -8 -8 Z\" "
                      "fill=\"#%06x\" stroke=\"#%06x\" stroke-width=\"2\"/>", x, y - 8,
                      (unsigned)(fill & 0xffffffu), (unsigned)(edge & 0xffffffu))) return false;
        } else {
            int w = x_at(c, task->end) - x;
            if (!emit(&svg, &left, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"16\" "
                      "rx=\"3\" fill=\"#%06x\" stroke=\"#%06x\" stroke-width=\"%d\"/>",
                      x, y - 8, w < 3 ? 3 : w, (unsigned)(fill & 0xffffffu),
                      (unsigned)(edge & 0xffffffu), task->flags & CRIT ? 2 : 1)) return false;
        }
    }
    return emit(&svg, &left, "</svg>");
}

bool verse_mermaid_gantt(lv_obj_t *parent, const char *first, const char *after,
                        const VerseTheme *theme, const VerseFonts *fonts)
{
    if (!parent || !first || !after || after <= first || !theme || !fonts ||
        (size_t)(after - first) > MAX_SOURCE || memchr(first, '\0', (size_t)(after - first)))
        return false;
    Chart c = {0};
    bool dated;
    if (!parse_chart(&c, first, after) || !schedule(&c, &dated) || !layout(&c, fonts, dated))
        return false;
    char svg[SVG_SIZE];
    if (!draw(&c, theme, svg)) return false;
    lv_obj_t *canvas = verse_mermaid_canvas(parent, WIDTH, c.height);
    if (!canvas) return false;
    if (!verse_mermaid_svg_render(canvas, svg, WIDTH, (uint32_t)c.height)) {
        lv_obj_delete(canvas);
        return false;
    }
    if (c.title[0]) verse_mermaid_label(canvas, c.title, 12, 10, WIDTH - 24,
                                       fonts->bold, theme->ink, LV_TEXT_ALIGN_CENTER);
    for (unsigned i = 0; i < c.ticks_n; ++i)
        verse_mermaid_label(canvas, c.ticks[i].text, c.ticks[i].x - 39,
                            c.axis_y - 5 - c.ticks[i].height,
                            78, fonts->caption, theme->muted, LV_TEXT_ALIGN_CENTER);
    for (unsigned i = 0; i < c.tasks_n; ++i) {
        const Task *task = &c.tasks[i];
        if (task->section_y)
            verse_mermaid_label(canvas, c.sections[task->section - 1u], 12, task->section_y,
                                WIDTH - 24, fonts->bold, theme->ink, LV_TEXT_ALIGN_LEFT);
        verse_mermaid_label(canvas, task->name, 12, task->y, LABEL_W,
                            fonts->caption, theme->ink, LV_TEXT_ALIGN_RIGHT);
    }
    return true;
}
