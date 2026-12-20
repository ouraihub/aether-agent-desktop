#include "inline_private.h"
#include "aether/markdown/document.h"

#include <stdlib.h>
#include <string.h>

/* Untyped runs are resolved against their neighbors before they become styles. */
_Static_assert(AETHER_MARKDOWN_BYTES <= UINT16_MAX, "Inline offsets must fit");
typedef enum MarkKind { STAR, LOW, TILDE, EQUAL, TAG, MARK_COUNT } MarkKind;

typedef struct Mark {
    size_t first, last, prev;
    MarkKind kind;
    bool closes;
} Mark;

typedef struct Parser {
    AetherMdInline *model;
    Mark *marks;
    size_t used, top, brackets;
    size_t floor[MARK_COUNT][6];
    uint16_t *ticks, *next_tick;
} Parser;

typedef struct Character {
    bool space, punct;
} Character;

bool aether_md_ascii_punct(unsigned char c)
{
    return (c >= 33 && c <= 47) || (c >= 58 && c <= 64) ||
           (c >= 91 && c <= 96) || (c >= 123 && c <= 126);
}

static uint32_t codepoint(const char *s, size_t at)
{
    unsigned char ch = (unsigned char)s[at++];
    if (ch < 128) {
        return ch;
    }
    uint32_t value = ch & (ch < 224 ? 31u : ch < 240 ? 15u : 7u);
    while (((unsigned char)s[at] & 192u) == 128u) {
        value = (value << 6) | ((unsigned char)s[at++] & 63u);
    }
    return value;
}

static Character classify(uint32_t c)
{
    return (Character){
        c == 0 || c == ' ' || (c >= 9 && c <= 13) || c == 0xa0 ||
        c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x202f ||
        c == 0x205f || c == 0x3000,
        c < 128 ? aether_md_ascii_punct((unsigned char)c) : aether_md_unicode_punct(c)
    };
}

static void flags(AetherMdInline *m, size_t first, size_t last, unsigned bits)
{
    for (size_t i = first; i < last; ++i) {
        m->cells[i] |= (uint16_t)bits;
    }
}

static void pair(AetherMdInline *m, size_t a, size_t b, size_t c, size_t d,
                 unsigned style)
{
    m->pairs[m->count++] = (MdPair){(uint16_t)a, (uint16_t)b, (uint16_t)c,
                                    (uint16_t)d, style};
    flags(m, a, b, MD_HIDDEN);
    flags(m, c, d, MD_HIDDEN);
}

static size_t run(const char *s, size_t first, size_t end)
{
    size_t at = first + 1;
    while (at < end && s[at] == s[first]) {
        ++at;
    }
    return at;
}

static bool matches(Mark opener, Mark closer, bool opens)
{
    if (opener.kind != closer.kind) {
        return false;
    }
    size_t a = opener.last - opener.first, b = closer.last - closer.first;
    if (closer.kind == STAR || closer.kind == LOW) {
        return !(opener.closes || opens) || (a + b) % 3 != 0 || a % 3 == b % 3;
    }
    return closer.kind == TAG || a == b;
}

static void resolve(Parser *p, Mark closer, bool opens)
{
    while (closer.closes && closer.first < closer.last) {
        size_t length = closer.last - closer.first;
        bool emphasis = closer.kind == STAR || closer.kind == LOW;
        size_t key = emphasis ? length % 3 + (opens ? 3u : 0u) : length == 1;
        size_t *floor = &p->floor[closer.kind][key];
        size_t i = p->top;
        while (i > *floor && !matches(p->marks[i], closer, opens)) {
            i = p->marks[i].prev;
        }
        if (i <= *floor) {
            *floor = p->top;
            break;
        }
        Mark *opener = &p->marks[i];
        size_t width = opener->last - opener->first;
        size_t left = emphasis ? (width >= 2 && length >= 2 ? 2u : 1u) : width;
        size_t right = emphasis ? left : length;
        unsigned style = emphasis ? (left == 2 ? AETHER_MD_BOLD : AETHER_MD_ITALIC) :
            closer.kind == TILDE ? AETHER_MD_STRIKE :
            closer.kind == EQUAL ? AETHER_MD_HIGHLIGHT : AETHER_MD_UNDERLINE;
        pair(p->model, opener->last - left, opener->last, closer.first,
             closer.first + right, style);
        opener->last -= left;
        closer.first += right;
        p->top = opener->first == opener->last ? opener->prev : i;
        /* A reused emphasis opener has a new length and may now match. */
        if (p->top == i) {
            memset(p->floor[closer.kind], 0, sizeof(p->floor[closer.kind]));
        }
    }
    if (opens && closer.first < closer.last) {
        closer.prev = p->top;
        p->top = ++p->used;
        p->marks[p->top] = closer;
    }
}

static size_t code(Parser *p, size_t first, size_t body, size_t end)
{
    AetherMdInline *m = p->model;
    const char *s = m->source;
    size_t width = body - first;
    uint16_t *head = &p->ticks[width];
    while (*head != end && *head < body) {
        *head = p->next_tick[*head];
    }
    size_t close = *head;
    if (close == end) {
        return body;
    }
    size_t last = close + width;
    if (s[body] == ' ' && s[close - 1] == ' ') {
        size_t at = body;
        while (at < close && s[at] == ' ') {
            ++at;
        }
        if (at < close) {
            ++body;
            --close;
        }
    }
    pair(m, first, body, close, last, AETHER_MD_CODE);
    flags(m, body, close, MD_LITERAL);
    return last;
}

static size_t destination(AetherMdInline *m, size_t at, size_t end)
{
    const char *s = m->source;
    if (end - at < 3 || s[at + 1] != '(') {
        return at + 1;
    }
    size_t depth = 1;
    char quote = 0;
    for (size_t i = at + 2; i < end; ++i) {
        char c = s[i];
        if (c == '\\' && i + 1 < end) {
            ++i;
        } else if (quote) {
            if (quote == c) {
                quote = 0;
            }
        } else if ((c == '"' || c == '\'' || c == '<') &&
                   (i == at + 2 || s[i - 1] == ' ')) {
            quote = c == '<' ? '>' : c;
        } else if (c == '(') {
            ++depth;
        } else if (c == ')' && --depth == 0) {
            flags(m, at, i + 1, MD_PROTECTED);
            return i + 1;
        }
    }
    return at + 1;
}

static size_t literal(Parser *p, size_t at, size_t end)
{
    AetherMdInline *m = p->model;
    const char *s = m->source;
    if (s[at] == '\\' && at + 1 < end &&
        aether_md_ascii_punct((unsigned char)s[at + 1])) {
        flags(m, at, at + 1, MD_HIDDEN);
        flags(m, at + 1, at + 2, MD_ESCAPED);
        return at + 2;
    }
    if (s[at] == '`') {
        return code(p, at, run(s, at, end), end);
    }
    if (s[at] == '$' && at + 1 < end && s[at + 1] != '$') {
        for (size_t j = at + 1; j < end; ++j) {
            if (s[j] == '\\' && j + 1 < end) {
                ++j;
            } else if (s[j] == '$' && j > at + 1) {
                flags(m, at, j + 1, MD_PROTECTED);
                return j + 1;
            }
        }
    }
    if (s[at] == '<' && end - at >= 4 && !memcmp(s + at, "<!--", 4)) {
        const char *close = strstr(s + at + 4, "-->");
        size_t last = close && close < s + end ? (size_t)(close - s) + 3 : end;
        flags(m, at, last, MD_PROTECTED);
        return last;
    }
    if (s[at] == '<' && at + 1 < end &&
        (s[at + 1] == '/' || (s[at + 1] >= 'A' && s[at + 1] <= 'Z') ||
         (s[at + 1] >= 'a' && s[at + 1] <= 'z'))) {
        if (end - at >= 3 && !memcmp(s + at, "<u>", 3)) {
            resolve(p, (Mark){at, at + 3, 0, TAG, false}, true);
            return at + 3;
        }
        if (end - at >= 4 && !memcmp(s + at, "</u>", 4)) {
            resolve(p, (Mark){at, at + 4, 0, TAG, true}, false);
            return at + 4;
        }
        const char *close = memchr(s + at + 1, '>', end - at - 1);
        if (close) {
            size_t last = (size_t)(close - s) + 1;
            flags(m, at, last, MD_PROTECTED);
            return last;
        }
    }
    if (s[at] == ']' && p->brackets) {
        --p->brackets;
        return destination(m, at, end);
    }
    if (s[at] == '[') {
        ++p->brackets;
    }
    return at;
}

/* The next equal-length raw run is the code closer, even if it follows a
 * backslash. The main scan decides which bytes can actually open a span. */
static void index_ticks(Parser *p, size_t first, size_t last)
{
    const char *s = p->model->source;
    for (size_t i = 1; i <= last - first; ++i) {
        p->ticks[i] = (uint16_t)last;
    }
    for (size_t i = last; i > first;) {
        if (s[i - 1] != '`') {
            --i;
            continue;
        }
        size_t end = i;
        do {
            --i;
        } while (i > first && s[i - 1] == '`');
        size_t width = end - i;
        p->next_tick[i] = p->ticks[width];
        p->ticks[width] = (uint16_t)i;
    }
}

static void prose(Parser *p, size_t first, size_t last)
{
    const char *s = p->model->source;
    p->used = p->top = p->brackets = 0;
    memset(p->floor, 0, sizeof(p->floor));
    index_ticks(p, first, last);
    for (size_t i = first; i < last;) {
        size_t next = literal(p, i, last);
        if (next != i) {
            i = next;
            continue;
        }
        MarkKind kind;
        switch (s[i]) {
        case '*': kind = STAR; break;
        case '_': kind = LOW; break;
        case '~': kind = TILDE; break;
        case '=': kind = EQUAL; break;
        default: ++i; continue;
        }
        next = run(s, i, last);
        if ((kind == TILDE && next - i > 2) ||
            (kind == EQUAL && next - i != 2)) {
            i = next;
            continue;
        }
        Character prev = {true, false}, after = {true, false};
        if (i > first) {
            size_t byte = i - 1;
            while (byte > first && ((unsigned char)s[byte] & 192u) == 128u) {
                --byte;
            }
            prev = classify(codepoint(s, byte));
        }
        if (next < last) {
            after = classify(codepoint(s, next));
        }
        bool left = !after.space && (!after.punct || prev.space || prev.punct);
        bool right = !prev.space && (!prev.punct || after.space || after.punct);
        bool opens = left && (kind != LOW || !right || prev.punct);
        bool closes = right && (kind != LOW || !left || after.punct);
        resolve(p, (Mark){i, next, 0, kind, closes}, opens);
        i = next;
    }
}

static void project(AetherMdInline *m, int *depth)
{
    for (unsigned style = AETHER_MD_BOLD; style <= AETHER_MD_HIGHLIGHT; style <<= 1) {
        memset(depth, 0, (m->size + 1) * sizeof(*depth));
        for (size_t i = 0; i < m->count; ++i) {
            MdPair p = m->pairs[i];
            if (p.style == style) {
                ++depth[p.body];
                --depth[p.end];
            }
        }
        int active = 0;
        for (size_t i = 0; i < m->size; ++i) {
            active += depth[i];
            if (active) {
                m->cells[i] |= (uint16_t)style;
            }
        }
    }
}

AetherMdInline *aether_md_inline_parse(const char *source)
{
    if (!source) {
        return NULL;
    }
    size_t size = strlen(source);
    if (size >= AETHER_MARKDOWN_BYTES) {
        return NULL;
    }
    AetherMdInline *m = calloc(1, sizeof(*m) + size * sizeof(*m->cells));
    size_t work_size = (size + 1) * sizeof(Mark);
    Mark *work = malloc(work_size + (2 * size + 1) * sizeof(uint16_t));
    if (!m || !work) {
        free(m);
        free(work);
        return NULL;
    }
    m->pairs = malloc((size / 2 + 1) * sizeof(*m->pairs));
    if (!m->pairs) {
        free(m);
        free(work);
        return NULL;
    }
    m->cells = (uint16_t *)(m + 1);
    m->source = source;
    m->size = size;
    uint16_t *ticks = (uint16_t *)(work + size + 1);
    Parser parser = {.model = m, .marks = work,
                     .ticks = ticks, .next_tick = ticks + size + 1};
    for (size_t i = 0; i < size;) {
        const char *lf = memchr(source + i, '\n', size - i);
        size_t end = lf ? (size_t)(lf - source) : size;
        AetherMarkdownFence fence;
        AetherMarkdownTableBlock table;
        if (aether_markdown_fenced_block(source + i, source + size, &fence)) {
            end = (size_t)(fence.after - source);
            flags(m, i, end, MD_PROTECTED);
            i = end;
        } else if (aether_markdown_table_block(source + i, source + size, &table)) {
            end = (size_t)(table.after - source);
            flags(m, i, end, MD_PROTECTED);
            i = end;
        } else {
            size_t first = aether_md_prose_start(source, i, end);
            flags(m, i, first, MD_PROTECTED);
            prose(&parser, first, end);
            i = lf ? end + 1 : end;
        }
    }
    project(m, (void *)work);
    free(work);
    return m;
}

void aether_md_inline_free(AetherMdInline *model)
{
    if (model) {
        free(model->pairs);
        free(model);
    }
}

bool aether_md_inline_glyph(const AetherMdInline *m, size_t offset, unsigned *styles)
{
    unsigned cell = m && offset < m->size ? m->cells[offset] : 0;
    *styles = cell & MD_STYLE_MASK;
    return (cell & MD_HIDDEN) == 0;
}
