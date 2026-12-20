#include "mermaid_sequence_model.h"
#include "mermaid_theme.h"

#include <stdlib.h>
#include <string.h>

static bool space(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static int high(int a, int b) { return a > b ? a : b; }

static char *trim(char *s)
{
    while (space(*s)) ++s;
    char *end = s + strlen(s);
    while (end > s && space(end[-1])) *--end = '\0';
    return s;
}

static bool word(char **s, const char *key)
{
    size_t n = strlen(key);
    if (strncmp(*s, key, n) || ((*s)[n] && !space((*s)[n]))) return false;
    *s = trim(*s + n);
    return true;
}

static bool label(char *s)
{
    if (strlen(s) > SQ_LABEL) return false;
    /* Interpret only Mermaid's explicit line breaks, never HTML. */
    for (char *p = s; *p; ++p) {
        size_t n = !strncmp(p, "<br/>", 5) ? 5u : !strncmp(p, "<br>", 4) ? 4u : 0u;
        if (n) { *p = '\n'; memmove(p + 1, p + n, strlen(p + n) + 1); }
    }
    return true;
}

static int person(Sequence *s, char *id)
{
    size_t n = strlen(id);
    if (!n || n > 48) return -1;
    for (const unsigned char *p = (const unsigned char *)id; *p; ++p) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p >= 0x80 || *p == '_' || *p == '.' ||
              (*p == '-' && p != (const unsigned char *)id && p[1] && p[1] != '-'))) return -1;
    }
    for (int i = 0; i < s->np; ++i) if (!strcmp(id, s->people[i].id)) return i;
    if (s->np == SQ_PEOPLE) return -1;
    s->people[s->np] = (SeqPerson){.id = id, .label = id};
    return s->np++;
}

static bool declaration(Sequence *s, char *line, bool actor, int box)
{
    char *tail = line;
    while (*tail && !space(*tail)) ++tail;
    if (*tail) *tail++ = '\0';
    tail = trim(tail);
    if (*tail && (!word(&tail, "as") || !*tail || !label(tail))) return false;
    int count = s->np, i = person(s, line);
    if (i < 0 || (box >= 0 && i != count)) return false;
    s->people[i].actor = actor;
    if (*tail) s->people[i].label = tail;
    return true;
}

static bool box_label(SeqBox *box, char *p)
{
    if (word(&p, "transparent")) { box->label = p; return label(p); }
    bool rgba = !strncmp(p, "rgba(", 5);
    if (rgba || !strncmp(p, "rgb(", 4)) {
        p += rgba ? 5 : 4;
        int count = rgba ? 4 : 3;
        for (int i = 0; i < count; ++i) {
            char *end;
            double v = strtod(p, &end);
            if (end == p || !(v >= 0 && v <= (i == 3 ? 1 : 255))) return false;
            while (space(*end)) ++end;
            if (*end != (i + 1 == count ? ')' : ',')) return false;
            p = end + 1;
            if (i == 3) box->opacity = (int)(v * 100 + 0.5);
            else box->color = (box->color << 8) | (uint32_t)v;
        }
        if (!rgba) box->opacity = 100;
        if (*p && !space(*p)) return false;
    } else {
        char *end = p;
        while (*end && !space(*end)) ++end;
        if (verse_mermaid_color(p, end, &box->color)) { p = end; box->opacity = 100; }
        else if (end - p == 4 && (!memcmp(p, "Aqua", 4) || !memcmp(p, "aqua", 4))) {
            p = end; box->color = 0x00ffff; box->opacity = 100;
        } else if (!strncmp(p, "hsl(", 4) || !strncmp(p, "hsla(", 5)) return false;
    }
    box->label = trim(p);
    return label(p);
}

static bool interaction(Sequence *s, char *line, SeqRow *r)
{
    char *colon = strchr(line, ':');
    if (!colon) return false;
    *colon = '\0';
    char *text = trim(colon + 1);
    if (!label(text)) return false;
    r->label = text;
    if (word(&line, "Note") || word(&line, "note")) {
        if (word(&line, "left") && word(&line, "of")) r->kind = LEFT_NOTE;
        else if (word(&line, "right") && word(&line, "of")) r->kind = RIGHT_NOTE;
        else if (word(&line, "over")) r->kind = OVER_NOTE;
        else return false;
        char *comma = strchr(line, ',');
        if (comma) {
            if (r->kind != OVER_NOTE) return false;
            *comma = '\0';
        }
        r->a = person(s, trim(line));
        r->b = comma ? person(s, trim(comma + 1)) : r->a;
        return r->a >= 0 && r->b >= 0;
    }
    static const struct { const char *token; SeqKind kind; } arrows[] = {
        {"-->>", DASH_ARROW}, {"->>", ARROW}, {"-->", DASH}, {"->", SOLID},
        {"--)", DASH_OPEN}, {"-)", OPEN}, {"--x", DASH_CROSS}, {"-x", CROSS}
    };
    if (s->nm == SQ_MESSAGES) return false;
    for (char *arrow = strchr(line, '-'); arrow; arrow = strchr(arrow + 1, '-')) {
        for (size_t i = 0; i < sizeof(arrows) / sizeof(arrows[0]); ++i) {
            size_t n = strlen(arrows[i].token);
            if (strncmp(arrow, arrows[i].token, n)) continue;
            *arrow = '\0';
            char *to = trim(arrow + n);
            if (*to == '+' || *to == '-') r->sign = *to++ == '+' ? 1 : -1;
            r->kind = arrows[i].kind;
            r->a = person(s, trim(line));
            r->b = person(s, trim(to));
            if (r->a < 0 || r->b < 0) return false;
            if (s->numbering) r->number = s->numbering++;
            ++s->nm;
            return true;
        }
    }
    return false;
}

bool verse_sequence_parse(Sequence *s, char *line)
{
    int stack[SQ_DEPTH], depth = 0, box = -1;
    bool header = false;
    while (*line) {
        char *p = line;
        while (space(*p)) ++p;
        bool comment = !strncmp(p, "%%", 2) && strncmp(p, "%%{", 3);
        size_t n = strcspn(line, comment ? "\n" : "\n;");
        line += n;
        if (*line) *line++ = '\0';
        p = trim(p);
        if (!*p || comment) continue;
        if (!header) { if (strcmp(p, "sequenceDiagram")) return false; header = true; continue; }
        bool actor = word(&p, "actor");
        if (actor || word(&p, "participant")) {
            if (!declaration(s, p, actor, box)) return false;
            continue;
        }
        if (box >= 0) {
            if (strcmp(p, "end") || s->boxes[box].first == s->np) return false;
            s->boxes[box].last = s->np - 1;
            box = -1; continue;
        }
        if (word(&p, "box")) {
            if (depth || s->nb == SQ_PEOPLE) return false;
            box = s->nb++;
            s->boxes[box].first = s->np;
            if (!box_label(&s->boxes[box], p)) return false;
            continue;
        }
        if (!strcmp(p, "autonumber")) { if (!s->numbering) s->numbering = 1; continue; }
        if (s->nr == SQ_ROWS) return false;
        SeqRow *r = &s->rows[s->nr];
        if (word(&p, "loop")) r->kind = LOOP;
        else if (word(&p, "alt")) r->kind = ALT;
        else if (word(&p, "opt")) r->kind = OPT;
        else if (word(&p, "par")) r->kind = PAR;
        if (r->kind >= LOOP) {
            if (depth == SQ_DEPTH || !label(p)) return false;
            r->label = p;
            r->depth = depth;
            stack[depth++] = s->nr;
            s->max_depth = high(s->max_depth, depth);
        } else if (!strcmp(p, "end")) {
            if (!depth) return false;
            s->rows[stack[--depth]].close = s->nr;
            r->kind = END;
        } else {
            bool alt = word(&p, "else");
            if (alt || word(&p, "and")) {
                if (!depth || s->rows[stack[depth - 1]].kind != (alt ? ALT : PAR) ||
                    !label(p)) return false;
                r->kind = BRANCH;
                r->depth = depth - 1;
                r->label = p;
            } else {
                bool on = word(&p, "activate");
                if (on || word(&p, "deactivate")) {
                    r->kind = on ? ON : OFF;
                    r->a = person(s, p);
                    if (r->a < 0) return false;
                } else if (!interaction(s, p, r)) return false;
            }
        }
        ++s->nr;
    }
    return header && s->np && !depth && box < 0;
}
