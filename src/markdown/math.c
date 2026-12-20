#include "math_internal.h"

#include <string.h>

typedef enum AtomKind {
    ORDINARY, OPEN, CLOSE, BINARY, PREFIX, RELATION, PUNCTUATION, OPERATOR, SPACE
} AtomKind;

typedef struct Atom {
    MathBox box;
    AtomKind kind;
    bool limits;
} Atom;

void math_fail_at(MathParser *p, const char *at, AetherMathResult error)
{
    if (p->error == AETHER_MATH_OK) {
        p->error = error;
        p->layout->error_offset = (size_t)(at - p->source);
    }
}

void math_fail(MathParser *p, AetherMathResult error)
{
    math_fail_at(p, p->cursor, error);
}

bool math_enter(MathParser *p, const char *at)
{
    if (p->depth == MATH_MAX_DEPTH) {
        math_fail_at(p, at, AETHER_MATH_LIMIT);
        return false;
    }
    ++p->depth;
    return true;
}

static bool matches(MathParser *p, const char *literal)
{
    const char *at = p->cursor;
    bool matched = math_take(p, literal);
    p->cursor = at;
    return matched;
}

static bool stop(MathParser *p, unsigned stops)
{
    if (p->cursor == p->end) {
        return true;
    }
    char c = *p->cursor;
    return ((stops & MATH_STOP_BRACE) && c == '}') ||
           ((stops & MATH_STOP_BRACKET) && c == ']') ||
           ((stops & MATH_STOP_RIGHT) && c == '\\' && matches(p, "\\right")) ||
           ((stops & MATH_STOP_ARRAY) && (c == '&' ||
             (c == '\\' && (matches(p, "\\\\") || matches(p, "\\end")))));
}

static AetherMathStyle font(AetherMathStyle style, AetherMathFont face)
{
    style.font = face;
    return style;
}

static Atom glyph_atom(MathParser *p, uint32_t glyph, AetherMathStyle style)
{
    AtomKind kind = ORDINARY;
    bool limits = false;
    switch (glyph) {
    case 0x2211: case 0x220f: case 0x2210: case 0x22c0: case 0x22c1:
    case 0x22c2: case 0x22c3: case 0x2a00: case 0x2a01: case 0x2a02:
    case 0x2a04:
        limits = style.level == 0;
        kind = OPERATOR;
        break;
    case 0x222b: case 0x222c: case 0x222d: case 0x222e:
        kind = OPERATOR;
        break;
    case '(': case '[': case '{': case 0x27e8: case 0x2308: case 0x230a:
        kind = OPEN;
        break;
    case ')': case ']': case '}': case 0x27e9: case 0x2309: case 0x230b:
        kind = CLOSE;
        break;
    case '+': case '-': case '*': case 0x2212: case 0x2213: case 0x00b1:
    case 0x00d7: case 0x00f7: case 0x22c5: case 0x2219: case 0x2218:
    case 0x2217: case 0x22c6: case 0x2216: case 0x2227: case 0x2228:
    case 0x2229: case 0x222a: case 0x228e: case 0x2295: case 0x2296:
    case 0x2297: case 0x2298: case 0x2299:
        kind = BINARY;
        break;
    case '=': case '<': case '>': case ':': case 0x00ac:
    case 0x2208: case 0x2209: case 0x220b: case 0x221d: case 0x2223:
    case 0x2224: case 0x2225: case 0x223c: case 0x2243: case 0x2245:
    case 0x2248: case 0x2260: case 0x2261: case 0x2264: case 0x2265:
    case 0x226a: case 0x226b: case 0x2282: case 0x2283: case 0x2286:
    case 0x2287: case 0x228a: case 0x228b: case 0x22a2: case 0x22a3:
    case 0x22a8: case 0x27c2:
        kind = RELATION;
        break;
    case ',': case ';':
        kind = PUNCTUATION;
        break;
    default:
        if ((glyph >= 0x2190 && glyph <= 0x21ff) ||
            (glyph >= 0x27f0 && glyph <= 0x27ff)) {
            kind = RELATION;
        }
        break;
    }
    bool variable = (glyph >= 'A' && glyph <= 'Z') ||
        (glyph >= 'a' && glyph <= 'z') || (glyph >= 0x03b1 && glyph <= 0x03f5) ||
        glyph == 0x0131 || glyph == 0x0237;
    if (!variable && !p->explicit_font && style.font == AETHER_MATH_ITALIC) {
        style.font = AETHER_MATH_UPRIGHT;
    }
    return (Atom){math_glyph(p, glyph, style), kind, limits};
}

static Atom atom(MathParser *p, AetherMathStyle style);

static MathBox enclosed(MathParser *p, AetherMathStyle style, unsigned stops,
                        const char *close, const char *at)
{
    if (!math_enter(p, at)) {
        return math_empty(p);
    }
    MathBox box = math_sequence(p, style, stops);
    if (p->error == AETHER_MATH_OK && !math_take(p, close)) {
        math_fail(p, AETHER_MATH_SYNTAX);
    }
    --p->depth;
    return box;
}

static MathBox argument(MathParser *p, AetherMathStyle style)
{
    if (p->error != AETHER_MATH_OK) {
        return math_empty(p);
    }
    math_space(p);
    const char *at = p->cursor;
    if (math_take(p, "{")) {
        return enclosed(p, style, MATH_STOP_BRACE, "}", at);
    }
    if (!math_enter(p, at)) {
        return math_empty(p);
    }
    Atom value = atom(p, style);
    if (value.kind == SPACE && value.box.width < 0) {
        value.box.width = 0;
    }
    --p->depth;
    return value.box;
}

static MathBox styled_argument(MathParser *p, AetherMathStyle style, AetherMathFont face)
{
    bool explicit_font = p->explicit_font;
    p->explicit_font = true;
    MathBox box = argument(p, font(style, face));
    p->explicit_font = explicit_font;
    return box;
}

static MathBox fraction(MathParser *p, AetherMathStyle style, const char *at,
                        bool bar, bool display)
{
    AetherMathStyle child = display ? style : math_smaller(style);
    MathBox top = argument(p, child);
    MathBox bottom = argument(p, child);
    p->token = at;
    if (p->error != AETHER_MATH_OK) {
        return top;
    }
    MathBox box = math_fraction(p, top, bottom, style, bar);
    return bar ? box : math_delimit(p, box, '(', ')', style);
}

static MathBox radical(MathParser *p, AetherMathStyle style, const char *at)
{
    MathBox index = math_empty(p);
    math_space(p);
    const char *bracket = p->cursor;
    if (math_take(p, "[")) {
        AetherMathStyle small = style;
        small.level = 2;
        index = enclosed(p, small, MATH_STOP_BRACKET, "]", bracket);
    }
    MathBox body = argument(p, style);
    p->token = at;
    return p->error == AETHER_MATH_OK ? math_root(p, index, body, style) : index;
}

static MathBox left_right(MathParser *p, AetherMathStyle style, const char *at)
{
    uint32_t left = math_fence(p);
    if (p->error != AETHER_MATH_OK) {
        return math_empty(p);
    }
    MathBox body = enclosed(p, style, MATH_STOP_RIGHT, "\\right", at);
    if (p->error != AETHER_MATH_OK) {
        return body;
    }
    uint32_t right = math_fence(p);
    p->token = at;
    return p->error == AETHER_MATH_OK ? math_delimit(p, body, left, right, style)
                                      : body;
}

static Atom command_word(MathParser *p, MathToken token, AetherMathStyle style,
                         const char *at)
{
    static const char *const functions[] = {
        "arccos", "arcsin", "arctan", "arg", "cos", "cosh", "cot", "coth",
        "csc", "deg", "dim", "exp", "hom", "ker", "lg", "ln", "log", "sec",
        "sin", "sinh", "tan", "tanh"
    };
    static const char *const centered[] = {
        "lim", "liminf", "limsup", "min", "max", "inf", "sup", "det", "gcd", "Pr"
    };
    Atom value = {math_empty(p), ORDINARY, false};
    if (math_equals(token, "frac") || math_equals(token, "tfrac") ||
        math_equals(token, "dfrac") || math_equals(token, "binom") ||
        math_equals(token, "tbinom") || math_equals(token, "dbinom")) {
        bool bar = token.text[token.length - 1] == 'c';
        value.box = fraction(p, style, at, bar, *token.text == 'd');
    } else if (math_equals(token, "sqrt")) {
        value.box = radical(p, style, at);
    } else if (math_equals(token, "left")) {
        value.box = left_right(p, style, at);
    } else if (math_equals(token, "begin")) {
        const char *name;
        size_t length;
        if (math_enter(p, at)) {
            if (math_name(p, &name, &length)) {
                value.box = math_array(p, name, length, style);
            }
            --p->depth;
        }
    } else if (math_equals(token, "mathrm")) {
        value.box = styled_argument(p, style, AETHER_MATH_UPRIGHT);
    } else if (math_equals(token, "mathit")) {
        value.box = styled_argument(p, style, AETHER_MATH_ITALIC);
    } else if (math_equals(token, "mathbf") || math_equals(token, "boldsymbol")) {
        value.box = styled_argument(p, style, AETHER_MATH_BOLD);
    } else if (math_equals(token, "text") || math_equals(token, "textrm") ||
               math_equals(token, "mbox")) {
        value.box = math_text(p, font(style, AETHER_MATH_UPRIGHT));
    } else if (math_equals(token, "textbf")) {
        value.box = math_text(p, font(style, AETHER_MATH_BOLD));
    } else if (math_equals(token, "textit")) {
        value.box = math_text(p, font(style, AETHER_MATH_ITALIC));
    } else if (math_equals(token, "operatorname")) {
        math_space(p);
        value.limits = math_take(p, "*") && style.level == 0;
        value.kind = OPERATOR;
        value.box = math_text(p, font(style, AETHER_MATH_UPRIGHT));
    } else {
        for (size_t i = 0; i < sizeof(centered) / sizeof(*centered); ++i) {
            if (math_equals(token, centered[i])) {
                value.limits = style.level == 0;
                value.kind = OPERATOR;
                break;
            }
        }
        for (size_t i = 0; value.kind != OPERATOR &&
             i < sizeof(functions) / sizeof(*functions); ++i) {
            if (math_equals(token, functions[i])) {
                value.kind = OPERATOR;
            }
        }
        if (value.kind == OPERATOR) {
            AetherMathStyle upright = font(style, AETHER_MATH_UPRIGHT);
            bool lim_phrase = math_equals(token, "liminf") || math_equals(token, "limsup");
            for (size_t i = 0; i < token.length && p->error == AETHER_MATH_OK; ++i) {
                MathBox letter = math_glyph(p, (unsigned char)token.text[i], upright);
                int32_t gap = lim_phrase && i == 3 ? (math_em(p, upright) + 5) / 6 : 0;
                math_append(p, &value.box, letter, gap);
            }
        } else {
            uint32_t glyph = math_symbol(token.text, token.length);
            if (glyph) {
                return glyph_atom(p, glyph, style);
            }
            bool misplaced = math_equals(token, "end") || math_equals(token, "right") ||
                math_equals(token, "limits") || math_equals(token, "nolimits");
            math_fail_at(p, at, misplaced ? AETHER_MATH_SYNTAX : AETHER_MATH_UNSUPPORTED);
        }
    }
    return value;
}

static Atom space_atom(MathParser *p, AetherMathStyle style, int32_t units)
{
    int32_t em = math_em(p, style);
    int32_t width = units < 0 ? -(em * -units + 17) / 18 : (em * units + 17) / 18;
    MathBox box = math_empty(p);
    box.width = width;
    return (Atom){box, SPACE, false};
}

static Atom command(MathParser *p, AetherMathStyle style, const char *at)
{
    MathToken token = math_control(p);
    if (p->error != AETHER_MATH_OK) {
        return (Atom){math_empty(p), ORDINARY, false};
    }
    if (token.length == 1) {
        unsigned char c = (unsigned char)*token.text;
        if (strchr("{}#$%&_", c)) {
            return glyph_atom(p, c, style);
        }
        switch (c) {
        case '|': return glyph_atom(p, 0x2016, style);
        case ',': return space_atom(p, style, 3);
        case ':': case '>': return space_atom(p, style, 4);
        case ';': return space_atom(p, style, 5);
        case '!': return space_atom(p, style, -3);
        case ' ': return space_atom(p, style, 6);
        case '\\': math_fail_at(p, at, AETHER_MATH_SYNTAX); break;
        default: math_fail_at(p, at, AETHER_MATH_UNSUPPORTED); break;
        }
        return (Atom){math_empty(p), ORDINARY, false};
    }
    if (math_equals(token, "quad")) return space_atom(p, style, 18);
    if (math_equals(token, "qquad")) return space_atom(p, style, 36);
    if (math_equals(token, "enspace")) return space_atom(p, style, 9);
    if (math_equals(token, "thinspace")) return space_atom(p, style, 3);
    if (math_equals(token, "negthinspace")) return space_atom(p, style, -3);
    return command_word(p, token, style, at);
}

static Atom atom(MathParser *p, AetherMathStyle style)
{
    const char *at = p->cursor;
    p->token = at;
    if (math_take(p, "{")) {
        return (Atom){enclosed(p, style, MATH_STOP_BRACE, "}", at), ORDINARY, false};
    }
    if (at != p->end && *at == '\\') {
        return command(p, style, at);
    }
    uint32_t glyph = math_codepoint(p);
    if (!glyph || glyph < ' ' || (glyph < 0x80 && strchr("}^_'&", (int)glyph))) {
        math_fail_at(p, at, AETHER_MATH_SYNTAX);
    } else if (glyph < 0x80 && strchr("$%#", (int)glyph)) {
        math_fail_at(p, at, AETHER_MATH_UNSUPPORTED);
    } else if (glyph == '~') {
        return space_atom(p, style, 6);
    } else {
        return glyph_atom(p, glyph == '-' ? 0x2212U : glyph, style);
    }
    return (Atom){math_empty(p), ORDINARY, false};
}

static MathBox primes(MathParser *p, AetherMathStyle style)
{
    static const uint32_t glyphs[] = {0x2032, 0x2033, 0x2034, 0x2057};
    MathBox row = math_empty(p);
    style.font = AETHER_MATH_UPRIGHT;
    do {
        p->token = p->cursor;
        unsigned count = 0;
        do {
            math_take(p, "'");
            math_space(p);
            ++count;
        } while (count < 4 && p->cursor != p->end && *p->cursor == '\'');
        math_append(p, &row, math_glyph(p, glyphs[count - 1], style), 0);
    } while (p->error == AETHER_MATH_OK && p->cursor != p->end && *p->cursor == '\'');
    return row;
}

static MathBox scripts(MathParser *p, AetherMathStyle style, Atom base)
{
    if (base.kind == SPACE || p->error != AETHER_MATH_OK) {
        return base.box;
    }
    math_space(p);
    if (base.kind == OPERATOR) {
        if (math_take(p, "\\limits")) base.limits = true;
        else if (math_take(p, "\\nolimits")) base.limits = false;
    }
    MathBox upper = math_empty(p), lower = upper;
    bool up = false, down = false;
    AetherMathStyle small = math_smaller(style);
    while (p->error == AETHER_MATH_OK) {
        math_space(p);
        if (p->cursor == p->end) {
            break;
        }
        char c = *p->cursor;
        if (c != '^' && c != '_' && c != '\'') {
            break;
        }
        if (c == '_' ? down : up) {
            math_fail(p, AETHER_MATH_SYNTAX);
        } else if (c == '_') {
            ++p->cursor;
            lower = argument(p, small);
            down = true;
        } else {
            if (c == '\'') {
                upper = primes(p, small);
                if (p->error == AETHER_MATH_OK && math_take(p, "^")) {
                    math_append(p, &upper, argument(p, small), 0);
                }
            } else {
                ++p->cursor;
                upper = argument(p, small);
            }
            up = true;
        }
    }
    return p->error == AETHER_MATH_OK && (up || down) ?
        math_scripts(p, base.box, upper, lower, style, base.limits) : base.box;
}

static int32_t spacing(MathParser *p, AetherMathStyle style, AtomKind before,
                       AtomKind after)
{
    if (before == SPACE || before == OPEN || after == CLOSE || after == PUNCTUATION) {
        return 0;
    }
    int32_t units = before == RELATION || after == RELATION ? 5 :
        before == BINARY || after == BINARY ? 4 :
        before == PUNCTUATION || before == OPERATOR || after == OPERATOR ? 3 : 0;
    if (!units || (style.level > 0 && units > 3)) {
        return 0;
    }
    return (math_em(p, style) * units + 17) / 18;
}

MathBox math_sequence(MathParser *p, AetherMathStyle style, unsigned stops)
{
    MathBox row = math_empty(p);
    AtomKind before = SPACE;
    int32_t pen = 0, extent = 0;
    while (p->error == AETHER_MATH_OK) {
        math_space(p);
        if (stop(p, stops)) break;
        Atom next = atom(p, style);
        MathBox item = scripts(p, style, next);
        if (p->error != AETHER_MATH_OK) {
            break;
        }
        if (next.kind == SPACE) {
            pen += item.width;
            pen = pen < 0 ? 0 : pen;
            continue;
        }
        if (next.kind == BINARY && before != ORDINARY && before != CLOSE &&
            before != OPERATOR) {
            next.kind = PREFIX;
        }
        row.width = pen;
        math_append(p, &row, item, spacing(p, style, before, next.kind));
        pen = row.width;
        extent = extent > pen ? extent : pen;
        before = next.kind;
    }
    row.width = extent > pen ? extent : pen;
    return row;
}

AetherMathResult aether_markdown_math_layout(const char *source, size_t length,
    AetherMathMeasure measure, void *context, AetherMathLayout *layout)
{
    layout->count = layout->error_offset = 0;
    layout->width = layout->height = layout->baseline = 0;
    if (length > AETHER_MATH_SOURCE_MAX) {
        layout->error_offset = AETHER_MATH_SOURCE_MAX;
        return AETHER_MATH_LIMIT;
    }
    MathParser p = {.source = source, .cursor = source, .end = source + length,
                    .token = source, .measure = measure, .context = context,
                    .layout = layout};
    MathBox box = math_sequence(&p, (AetherMathStyle){0, AETHER_MATH_ITALIC}, 0);
    if (p.error != AETHER_MATH_OK) {
        layout->count = 0;
        return p.error;
    }
    math_shift(&p, box, 0, box.up);
    layout->width = box.width;
    layout->height = box.up + box.down;
    layout->baseline = box.up;
    return AETHER_MATH_OK;
}
