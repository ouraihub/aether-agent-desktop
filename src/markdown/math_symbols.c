#include "math_internal.h"

#include <string.h>

static bool letter(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

void math_space(MathParser *p)
{
    while (p->cursor != p->end &&
           (*p->cursor == ' ' || (*p->cursor >= '\t' && *p->cursor <= '\r'))) {
        ++p->cursor;
    }
}

bool math_take(MathParser *p, const char *literal)
{
    size_t length = strlen(literal);
    if ((size_t)(p->end - p->cursor) < length ||
        memcmp(p->cursor, literal, length) != 0) {
        return false;
    }
    const char *after = p->cursor + length;
    if (length > 1 && literal[0] == '\\' && letter(literal[length - 1]) &&
        after != p->end && letter(*after)) {
        return false;
    }
    p->cursor = after;
    return true;
}

bool math_equals(MathToken token, const char *literal)
{
    return strlen(literal) == token.length &&
        memcmp(token.text, literal, token.length) == 0;
}

uint32_t math_codepoint(MathParser *p)
{
    const char *at = p->cursor;
    if (at == p->end) {
        math_fail(p, AETHER_MATH_SYNTAX);
        return 0;
    }
    uint32_t first = (unsigned char)*at;
    if (first < 0x80) {
        if (first && first != 0x7f) {
            ++p->cursor;
            return first;
        }
        math_fail(p, AETHER_MATH_SYNTAX);
        return 0;
    }
    unsigned n = first < 0xe0 ? 2U : first < 0xf0 ? 3U : 4U;
    if (first >= 0xc2 && first <= 0xf4 && (size_t)(p->end - at) >= n) {
        uint32_t glyph = first & (0x7fU >> n);
        for (unsigned i = 1; i < n; ++i) {
            uint32_t byte = (unsigned char)at[i];
            if ((byte & 0xc0) != 0x80) {
                math_fail(p, AETHER_MATH_SYNTAX);
                return 0;
            }
            glyph = (glyph << 6) | (byte & 0x3f);
        }
        uint32_t minimum = n == 2 ? 0x80U : n == 3 ? 0x800U : 0x10000U;
        if (glyph >= minimum && glyph <= 0x10ffff &&
            !(glyph >= 0xd800 && glyph <= 0xdfff)) {
            p->cursor += n;
            return glyph;
        }
    }
    math_fail(p, AETHER_MATH_SYNTAX);
    return 0;
}

MathToken math_control(MathParser *p)
{
    ++p->cursor;
    const char *name = p->cursor;
    if (p->cursor == p->end) {
        math_fail_at(p, name - 1, AETHER_MATH_SYNTAX);
    } else if (letter(*name)) {
        do {
            ++p->cursor;
        } while (p->cursor != p->end && letter(*p->cursor));
    } else {
        math_codepoint(p);
    }
    return (MathToken){name, (size_t)(p->cursor - name)};
}

static uint32_t text_control(MathParser *p, const char *at)
{
    MathToken token = math_control(p);
    if (token.length == 1 && strchr("{}#$%&_ ", *token.text)) {
        return (unsigned char)*token.text;
    }
    if (math_equals(token, "textbackslash")) {
        return '\\';
    }
    if (math_equals(token, "textasciicircum")) {
        return '^';
    }
    if (math_equals(token, "textasciitilde")) {
        return '~';
    }
    math_fail_at(p, at, AETHER_MATH_UNSUPPORTED);
    return 0;
}

MathBox math_text(MathParser *p, AetherMathStyle style)
{
    MathBox row = math_empty(p);
    math_space(p);
    const char *start = p->cursor;
    if (!math_take(p, "{")) {
        math_fail(p, AETHER_MATH_SYNTAX);
        return row;
    }
    if (!math_enter(p, start)) {
        return row;
    }
    while (p->error == AETHER_MATH_OK && p->cursor != p->end &&
           *p->cursor != '}') {
        const char *at = p->cursor;
        if (*at == '{') {
            math_append(p, &row, math_text(p, style), 0);
            continue;
        }
        uint32_t glyph = *at == '\\' ? text_control(p, at) : math_codepoint(p);
        if (*at != '\\' && (glyph == '$' || glyph == '#' || glyph == '%')) {
            math_fail_at(p, at, AETHER_MATH_UNSUPPORTED);
        } else if (glyph >= '\t' && glyph <= '\r') {
            glyph = ' ';
        } else if (glyph < ' ') {
            math_fail_at(p, at, AETHER_MATH_SYNTAX);
        }
        if (p->error == AETHER_MATH_OK) {
            p->token = at;
            math_append(p, &row, math_glyph(p, glyph, style), 0);
        }
    }
    if (p->error == AETHER_MATH_OK && !math_take(p, "}")) {
        math_fail(p, AETHER_MATH_SYNTAX);
    }
    --p->depth;
    return row;
}

uint32_t math_fence(MathParser *p)
{
    math_space(p);
    const char *at = p->cursor;
    uint32_t glyph;
    if (at != p->end && *at == '\\') {
        MathToken token = math_control(p);
        if (token.length == 1 && strchr("{}|", *token.text)) {
            glyph = *token.text == '|' ? 0x2016U : (unsigned char)*token.text;
        } else {
            glyph = math_symbol(token.text, token.length);
            if (!glyph) {
                math_fail_at(p, at, AETHER_MATH_UNSUPPORTED);
                return 0;
            }
        }
    } else {
        glyph = math_codepoint(p);
        if (glyph == '{' || glyph == '}') {
            math_fail_at(p, at, AETHER_MATH_SYNTAX);
            return 0;
        }
    }
    switch (glyph) {
    case '.': return 0;
    case '<': return 0x27e8;
    case '>': return 0x27e9;
    case '(': case ')': case '[': case ']': case '{': case '}':
    case '|': case '/': case '\\': case 0x2016: case 0x27e8: case 0x27e9:
    case 0x2308: case 0x2309: case 0x230a: case 0x230b:
        return glyph;
    case 0x2191: case 0x2193: case 0x2195:
    case 0x21d1: case 0x21d3: case 0x21d5:
        math_fail_at(p, at, AETHER_MATH_UNSUPPORTED);
        break;
    default:
        math_fail_at(p, at, AETHER_MATH_SYNTAX);
        break;
    }
    return 0;
}

bool math_name(MathParser *p, const char **name, size_t *length)
{
    math_space(p);
    if (!math_take(p, "{")) {
        math_fail(p, AETHER_MATH_SYNTAX);
        return false;
    }
    *name = p->cursor;
    while (p->cursor != p->end && letter(*p->cursor)) {
        ++p->cursor;
    }
    if (p->cursor == *name) {
        math_fail(p, AETHER_MATH_SYNTAX);
        return false;
    }
    math_take(p, "*");
    *length = (size_t)(p->cursor - *name);
    if (!math_take(p, "}")) {
        math_fail(p, AETHER_MATH_SYNTAX);
        return false;
    }
    return true;
}

uint32_t math_symbol(const char *name, size_t length)
{
    static const struct { const char *name; uint16_t glyph; } symbols[] = {
        {"alpha", 0x03b1}, {"beta", 0x03b2}, {"gamma", 0x03b3},
        {"delta", 0x03b4}, {"epsilon", 0x03f5}, {"varepsilon", 0x03b5},
        {"zeta", 0x03b6}, {"eta", 0x03b7}, {"theta", 0x03b8},
        {"vartheta", 0x03d1}, {"iota", 0x03b9}, {"kappa", 0x03ba},
        {"varkappa", 0x03f0}, {"lambda", 0x03bb}, {"mu", 0x03bc},
        {"nu", 0x03bd}, {"xi", 0x03be}, {"omicron", 0x03bf},
        {"pi", 0x03c0}, {"varpi", 0x03d6}, {"rho", 0x03c1},
        {"varrho", 0x03f1}, {"sigma", 0x03c3}, {"varsigma", 0x03c2},
        {"tau", 0x03c4}, {"upsilon", 0x03c5}, {"phi", 0x03d5},
        {"varphi", 0x03c6}, {"chi", 0x03c7}, {"psi", 0x03c8},
        {"omega", 0x03c9}, {"Gamma", 0x0393}, {"Delta", 0x0394},
        {"Theta", 0x0398}, {"Lambda", 0x039b}, {"Xi", 0x039e},
        {"Pi", 0x03a0}, {"Sigma", 0x03a3}, {"Upsilon", 0x03a5},
        {"Phi", 0x03a6}, {"Psi", 0x03a8}, {"Omega", 0x03a9},
        {"aleph", 0x2135}, {"ell", 0x2113}, {"hbar", 0x210f},
        {"imath", 0x0131}, {"jmath", 0x0237}, {"wp", 0x2118},
        {"Re", 0x211c}, {"Im", 0x2111}, {"nabla", 0x2207},
        {"partial", 0x2202}, {"infty", 0x221e}, {"emptyset", 0x2205},
        {"varnothing", 0x2205}, {"forall", 0x2200}, {"exists", 0x2203},
        {"nexists", 0x2204}, {"neg", 0x00ac}, {"lnot", 0x00ac},
        {"top", 0x22a4}, {"bot", 0x22a5}, {"angle", 0x2220},
        {"triangle", 0x25b3}, {"square", 0x25a1}, {"Box", 0x25a1},
        {"prime", 0x2032}, {"degree", 0x00b0}, {"circ", 0x2218},
        {"ast", 0x2217}, {"star", 0x22c6}, {"times", 0x00d7},
        {"div", 0x00f7}, {"cdot", 0x22c5}, {"bullet", 0x2219},
        {"pm", 0x00b1}, {"mp", 0x2213}, {"oplus", 0x2295},
        {"ominus", 0x2296}, {"otimes", 0x2297}, {"oslash", 0x2298},
        {"odot", 0x2299}, {"setminus", 0x2216}, {"cup", 0x222a},
        {"cap", 0x2229}, {"wedge", 0x2227}, {"land", 0x2227},
        {"vee", 0x2228}, {"lor", 0x2228}, {"uplus", 0x228e},
        {"le", 0x2264}, {"leq", 0x2264}, {"ge", 0x2265},
        {"geq", 0x2265}, {"ne", 0x2260}, {"neq", 0x2260},
        {"ll", 0x226a}, {"gg", 0x226b}, {"equiv", 0x2261},
        {"approx", 0x2248}, {"sim", 0x223c}, {"simeq", 0x2243},
        {"cong", 0x2245}, {"propto", 0x221d}, {"in", 0x2208},
        {"notin", 0x2209}, {"ni", 0x220b}, {"owns", 0x220b},
        {"subset", 0x2282}, {"supset", 0x2283}, {"subseteq", 0x2286},
        {"supseteq", 0x2287}, {"subsetneq", 0x228a}, {"supsetneq", 0x228b},
        {"mid", 0x2223}, {"nmid", 0x2224}, {"parallel", 0x2225},
        {"perp", 0x27c2}, {"vdash", 0x22a2}, {"dashv", 0x22a3},
        {"models", 0x22a8}, {"therefore", 0x2234}, {"because", 0x2235},
        {"to", 0x2192}, {"gets", 0x2190}, {"rightarrow", 0x2192},
        {"leftarrow", 0x2190}, {"leftrightarrow", 0x2194},
        {"uparrow", 0x2191}, {"downarrow", 0x2193}, {"updownarrow", 0x2195},
        {"Rightarrow", 0x21d2}, {"Leftarrow", 0x21d0},
        {"Leftrightarrow", 0x21d4}, {"Uparrow", 0x21d1},
        {"Downarrow", 0x21d3}, {"Updownarrow", 0x21d5},
        {"implies", 0x27f9}, {"impliedby", 0x27f8}, {"iff", 0x27fa},
        {"longrightarrow", 0x27f6}, {"longleftarrow", 0x27f5},
        {"longleftrightarrow", 0x27f7}, {"Longrightarrow", 0x27f9},
        {"Longleftarrow", 0x27f8}, {"Longleftrightarrow", 0x27fa},
        {"mapsto", 0x21a6}, {"longmapsto", 0x27fc}, {"hookrightarrow", 0x21aa},
        {"hookleftarrow", 0x21a9}, {"nearrow", 0x2197}, {"searrow", 0x2198},
        {"nwarrow", 0x2196}, {"swarrow", 0x2199},
        {"sum", 0x2211}, {"prod", 0x220f}, {"coprod", 0x2210},
        {"int", 0x222b}, {"iint", 0x222c}, {"iiint", 0x222d},
        {"oint", 0x222e}, {"bigwedge", 0x22c0}, {"bigvee", 0x22c1},
        {"bigcap", 0x22c2}, {"bigcup", 0x22c3}, {"biguplus", 0x2a04},
        {"bigoplus", 0x2a01}, {"bigotimes", 0x2a02}, {"bigodot", 0x2a00},
        {"lbrace", '{'}, {"rbrace", '}'}, {"lbrack", '['}, {"rbrack", ']'},
        {"langle", 0x27e8}, {"rangle", 0x27e9}, {"lceil", 0x2308},
        {"rceil", 0x2309}, {"lfloor", 0x230a}, {"rfloor", 0x230b},
        {"vert", '|'}, {"lvert", '|'}, {"rvert", '|'},
        {"Vert", 0x2016}, {"lVert", 0x2016}, {"rVert", 0x2016},
        {"backslash", '\\'}, {"slash", '/'}, {"ldots", 0x2026},
        {"dots", 0x2026}, {"cdots", 0x22ef}, {"vdots", 0x22ee},
        {"ddots", 0x22f1}, {"surd", 0x221a}, {"checkmark", 0x2713},
    };
    for (size_t i = 0; i < sizeof(symbols) / sizeof(*symbols); ++i) {
        if (strncmp(symbols[i].name, name, length) == 0 &&
            symbols[i].name[length] == '\0') {
            return symbols[i].glyph;
        }
    }
    return 0;
}
