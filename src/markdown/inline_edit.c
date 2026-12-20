#include "inline_private.h"
#include "aether/markdown/document.h"

#include <string.h>

static bool boundary(const AetherMdInline *m, size_t p)
{
    return p == m->size || ((unsigned char)m->source[p] & 192u) != 128u;
}

static bool selection(const AetherMdInline *m, size_t first, size_t last)
{
    if (!m || first >= last || last > m->size || !boundary(m, first) ||
        !boundary(m, last) || (last < m->size && (m->cells[last] & MD_ESCAPED))) {
        return false;
    }
    for (size_t i = first; i < last; ++i) {
        if ((m->cells[i] & MD_PROTECTED) || m->source[i] == '\n' ||
            m->source[i] == '\r') {
            return false;
        }
    }
    return true;
}

static bool exact(const AetherMdInline *m, MdPair p, size_t a, size_t b)
{
    while (a < b && (m->cells[a] & MD_HIDDEN)) {
        ++a;
    }
    while (a < b && (m->cells[b - 1] & MD_HIDDEN)) {
        --b;
    }
    size_t first = p.body, last = p.end;
    while (first < last && (m->cells[first] & MD_HIDDEN)) {
        ++first;
    }
    while (first < last && (m->cells[last - 1] & MD_HIDDEN)) {
        --last;
    }
    return a == first && b == last;
}

static bool owns(const AetherMdInline *m, MdPair p, size_t a, size_t b)
{
    return (a <= p.first && b >= p.last) || exact(m, p, a, b);
}

AetherMdFormatState aether_md_format_state(const AetherMdInline *m,
                                           size_t first, size_t last)
{
    AetherMdFormatState state = {0};
    if (!selection(m, first, last)) {
        return state;
    }
    unsigned all = MD_STYLE_MASK, any = 0;
    bool visible = false;
    bool literal = false;
    for (size_t i = first; i < last; ++i) {
        unsigned cell = m->cells[i];
        if (!(cell & MD_HIDDEN)) {
            visible = true;
            any |= cell & MD_STYLE_MASK;
            all &= cell;
            literal |= (cell & MD_LITERAL) != 0;
        }
    }
    if (!visible) {
        return state;
    }
    state.active = all;
    state.available = literal ? 0u : MD_STYLE_MASK;
    state.clear = any != 0;
    bool code_removable = false;
    for (size_t i = 0; i < m->count; ++i) {
        MdPair p = m->pairs[i];
        if (p.first >= last || p.last <= first) {
            continue;
        }
        bool whole = owns(m, p, first, last);
        if (!whole && (first < p.body || last > p.end)) {
            state.available = 0;
            state.clear = false;
            return state;
        }
        if (p.style == AETHER_MD_CODE) {
            code_removable |= whole;
            if (!whole) {
                state.clear = false;
            }
        } else if (!whole) {
            if (all & p.style) {
                state.available &= ~p.style;
            }
            state.clear = false;
        }
    }
    if (literal && code_removable && (all & AETHER_MD_CODE)) {
        state.available = AETHER_MD_CODE;
    }
    if (!literal && any) {
        /* Code is a literal conversion, not another copy of prose markup. */
        state.available &= ~(unsigned)AETHER_MD_CODE;
    }
    return state;
}

static bool put(char *out, size_t capacity, size_t *used, const char *s, size_t n)
{
    if (n >= capacity - *used) {
        return false;
    }
    memcpy(out + *used, s, n);
    *used += n;
    out[*used] = '\0';
    return true;
}

static size_t first_visible(const AetherMdInline *m, size_t from, size_t to)
{
    while (from < to && (m->cells[from] & MD_HIDDEN)) {
        ++from;
    }
    return from;
}

static bool same_display(const AetherMdInline *m, const AetherMdInline *next,
                         size_t first, size_t last, unsigned add, unsigned remove)
{
    size_t a = 0, b = 0;
    for (;;) {
        a = first_visible(m, a, m->size);
        b = first_visible(next, b, next->size);
        if (a == m->size || b == next->size) {
            return a == m->size && b == next->size;
        }
        unsigned expected = m->cells[a] & MD_STYLE_MASK;
        if (a >= first && a < last) {
            expected = (expected | add) & ~remove;
        }
        if (m->source[a] != next->source[b] ||
            expected != ((unsigned)next->cells[b] & MD_STYLE_MASK)) {
            return false;
        }
        ++a;
        ++b;
    }
}

static bool validate(const AetherMdInline *m, size_t first, size_t last,
                     unsigned add, unsigned remove, const char *out, AetherMdEdit *edit)
{
    size_t len = strlen(out);
    size_t size = m->size - (edit->last - edit->first);
    if (len >= AETHER_MARKDOWN_BYTES - size) {
        return false;
    }
    char combined[AETHER_MARKDOWN_BYTES];
    memcpy(combined, m->source, edit->first);
    memcpy(combined + edit->first, out, len);
    memcpy(combined + edit->first + len, m->source + edit->last, m->size - edit->last + 1);
    AetherMdInline *next = aether_md_inline_parse(combined);
    bool changed = len != edit->last - edit->first ||
                   memcmp(out, m->source + edit->first, len) != 0;
    bool ok = changed && next && same_display(m, next, first, last, add, remove);
    if (ok) {
        size_t begin = edit->first, end = begin + len;
        edit->selection_first = first_visible(next, begin, end) - begin;
        while (end > begin && (next->cells[end - 1] & MD_HIDDEN)) {
            --end;
        }
        edit->selection_last = end - begin;
    }
    aether_md_inline_free(next);
    return ok;
}

static bool unwrap(const AetherMdInline *m, size_t first, size_t last, unsigned remove,
                   char *out, size_t capacity, AetherMdEdit *edit, bool escape)
{
    /* A paired delimiter consumes >= 2 bytes. Mark removals once; never
     * infer a pair from two unrelated runs at the selection edges. */
    unsigned char skip[AETHER_MARKDOWN_BYTES] = {0};
    *edit = (AetherMdEdit){first, last, 0, 0};
    for (size_t i = 0; i < m->count; ++i) {
        MdPair p = m->pairs[i];
        if (!(p.style & remove) || p.first >= last || p.last <= first ||
            !owns(m, p, first, last)) {
            continue;
        }
        if (p.first < edit->first) {
            edit->first = p.first;
        }
        if (p.last > edit->last) {
            edit->last = p.last;
        }
        memset(skip + p.first, 1, p.body - p.first);
        memset(skip + p.end, 1, p.last - p.end);
    }
    size_t used = 0;
    out[0] = '\0';
    for (size_t i = edit->first; i < edit->last; ++i) {
        char ch = m->source[i];
        if (skip[i]) {
            continue;
        }
        if (escape && (remove & AETHER_MD_CODE) && (m->cells[i] & MD_LITERAL) &&
            i >= first && i < last && aether_md_ascii_punct((unsigned char)ch) &&
            !put(out, capacity, &used, "\\", 1)) {
            return false;
        }
        if (!put(out, capacity, &used, &ch, 1)) {
            return false;
        }
    }
    return validate(m, first, last, 0, remove, out, edit);
}

static bool wrap_code(const AetherMdInline *m, size_t a, size_t b,
                      char *out, size_t capacity, size_t *used)
{
    size_t widest = 0, run = 0;
    char head = '\0', tail = '\0';
    bool nonspace = false;
    for (size_t i = a; i < b; ++i) {
        if (m->cells[i] & MD_HIDDEN) {
            continue;
        }
        char ch = m->source[i];
        if (!head) {
            head = ch;
        }
        tail = ch;
        nonspace |= ch != ' ';
        run = ch == '`' ? run + 1 : 0;
        if (run > widest) {
            widest = run;
        }
    }
    size_t width = widest + 1;
    bool pad = head == '`' || tail == '`' || (nonspace && head == ' ' && tail == ' ');
    if (width >= capacity || !head) {
        return false;
    }
    memset(out, '`', width);
    *used = width;
    if (pad && !put(out, capacity, used, " ", 1)) {
        return false;
    }
    for (size_t i = a; i < b; ++i) {
        if (!(m->cells[i] & MD_HIDDEN) && !put(out, capacity, used, m->source + i, 1)) {
            return false;
        }
    }
    if ((pad && !put(out, capacity, used, " ", 1)) || width >= capacity - *used) {
        return false;
    }
    memset(out + *used, '`', width);
    *used += width;
    out[*used] = '\0';
    return true;
}

static bool wrap(const AetherMdInline *m, size_t first, size_t last,
                 AetherMdStyle style, const char *left, const char *right,
                 char *out, size_t capacity, AetherMdEdit *edit)
{
    size_t used = 0;
    bool ok = style == AETHER_MD_CODE ?
        wrap_code(m, edit->first, edit->last, out, capacity, &used) :
        put(out, capacity, &used, left, strlen(left)) &&
        put(out, capacity, &used, m->source + edit->first, edit->last - edit->first) &&
        put(out, capacity, &used, right, strlen(right));
    return ok && validate(m, first, last, (unsigned)style, 0, out, edit);
}

bool aether_md_inline_edit(const AetherMdInline *m, size_t first, size_t last,
                           AetherMdStyle style, char *out, size_t capacity,
                           AetherMdEdit *edit)
{
    if (!out || !capacity || !edit) {
        return false;
    }
    AetherMdFormatState state = aether_md_format_state(m, first, last);
    if (style == AETHER_MD_CLEAR || (state.active & (unsigned)style)) {
        if (style == AETHER_MD_CLEAR ? !state.clear : !(state.available & (unsigned)style)) {
            return false;
        }
        unsigned remove = style == AETHER_MD_CLEAR ? MD_STYLE_MASK : (unsigned)style;
        return unwrap(m, first, last, remove, out, capacity, edit, false) ||
               ((remove & AETHER_MD_CODE) &&
                unwrap(m, first, last, remove, out, capacity, edit, true));
    }
    const char *left, *right;
    switch (style) {
    case AETHER_MD_BOLD: left = right = "**"; break;
    case AETHER_MD_ITALIC: left = right = "*"; break;
    case AETHER_MD_UNDERLINE: left = "<u>"; right = "</u>"; break;
    case AETHER_MD_STRIKE: left = right = "~~"; break;
    case AETHER_MD_HIGHLIGHT: left = right = "=="; break;
    case AETHER_MD_CODE: left = right = ""; break;
    default: return false;
    }
    if (!(state.available & (unsigned)style)) {
        return false;
    }
    *edit = (AetherMdEdit){first, last, 0, 0};
    if (first && (m->cells[first] & MD_ESCAPED)) {
        --edit->first;
    }
    if (wrap(m, first, last, style, left, right, out, capacity, edit)) {
        return true;
    }
    /* Source mode may select whole wrappers, paper mode only their glyphs. */
    for (size_t i = 0; i < m->count; ++i) {
        MdPair p = m->pairs[i];
        if (exact(m, p, first, last)) {
            if (p.first < edit->first) {
                edit->first = p.first;
            }
            if (p.last > edit->last) {
                edit->last = p.last;
            }
        }
    }
    return (edit->first != first || edit->last != last) &&
           wrap(m, first, last, style, left, right, out, capacity, edit);
}
