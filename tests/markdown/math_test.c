#include "aether/markdown/math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
        return 1; \
    } \
} while (0)

static AetherMathMetrics measure(void *context, uint32_t glyph,
                                 AetherMathStyle style)
{
    (void)context;
    const int32_t em = 24 - 6 * style.level;
    const int32_t width = glyph == 'i' ? em / 4 :
                          glyph == 'W' ? em : em / 2;
    return (AetherMathMetrics){width, 3 * em / 4, em / 4, em};
}

#define FIXTURE \
    AetherMathOp ops[128]; \
    AetherMathLayout layout = {.ops = ops, .capacity = sizeof(ops) / sizeof(*ops)}

static AetherMathResult text(AetherMathLayout *layout, const char *source)
{
    return aether_markdown_math_layout(source, strlen(source), measure, NULL,
                                       layout);
}

static const AetherMathOp *glyph_at(const AetherMathLayout *layout,
                                    uint32_t glyph, size_t occurrence)
{
    for (size_t i = 0; i < layout->count; ++i) {
        const AetherMathOp *op = &layout->ops[i];
        if (op->kind == AETHER_MATH_GLYPH && op->glyph == glyph) {
            if (!occurrence) {
                return op;
            }
            --occurrence;
        }
    }
    return NULL;
}

static int32_t right(const AetherMathOp *op)
{
    return op->x + measure(NULL, op->glyph, op->style).width;
}

static int32_t top(const AetherMathOp *op)
{
    return op->y - measure(NULL, op->glyph, op->style).ascent;
}

static int32_t bottom(const AetherMathOp *op)
{
    return op->y + measure(NULL, op->glyph, op->style).descent;
}

static bool centered(const AetherMathOp *a, const AetherMathOp *b,
                     const AetherMathOp *c, const AetherMathOp *d)
{
    return abs((a->x + right(b)) - (c->x + right(d))) <= 2;
}

static bool inside_box(const AetherMathLayout *layout)
{
    for (size_t i = 0; i < layout->count; ++i) {
        const AetherMathOp *op = &layout->ops[i];
        if (op->x < 0 || op->x > layout->width ||
            op->y < 0 || op->y > layout->height) {
            return false;
        }
        if (op->kind == AETHER_MATH_GLYPH) {
            if (right(op) > layout->width || top(op) < 0 ||
                bottom(op) > layout->height) {
                return false;
            }
        } else if (op->x2 < 0 || op->x2 > layout->width ||
                   op->y2 < 0 || op->y2 > layout->height || op->weight <= 0) {
            return false;
        }
    }
    return true;
}

static int reference(void)
{
    FIXTURE;
    CHECK(text(&layout, "a_{ij}^{2} + b^3_{2}=x^{t} + y' + x''_{12}") ==
          AETHER_MATH_OK);
    const AetherMathOp *a = glyph_at(&layout, 'a', 0);
    const AetherMathOp *i = glyph_at(&layout, 'i', 0);
    const AetherMathOp *j = glyph_at(&layout, 'j', 0);
    const AetherMathOp *sup = glyph_at(&layout, '2', 0);
    const AetherMathOp *b = glyph_at(&layout, 'b', 0);
    const AetherMathOp *three = glyph_at(&layout, '3', 0);
    const AetherMathOp *sub = glyph_at(&layout, '2', 1);
    const AetherMathOp *eq = glyph_at(&layout, '=', 0);
    const AetherMathOp *x = glyph_at(&layout, 'x', 0);
    const AetherMathOp *t = glyph_at(&layout, 't', 0);
    const AetherMathOp *y = glyph_at(&layout, 'y', 0);
    const AetherMathOp *prime = glyph_at(&layout, 0x2032, 0);
    const AetherMathOp *last = glyph_at(&layout, 'x', 1);
    const AetherMathOp *double_prime = glyph_at(&layout, 0x2033, 0);
    const AetherMathOp *one = glyph_at(&layout, '1', 0);
    const AetherMathOp *two = glyph_at(&layout, '2', 2);
    CHECK(a && i && j && sup && b && three && sub && eq && x && t && y);
    CHECK(prime && last && double_prime && one && two);
    CHECK(a->y == layout.baseline && b->y == a->y && eq->y == a->y);
    CHECK(x->y == a->y && y->y == a->y && last->y == a->y);
    CHECK(i->x >= right(a) && j->x >= right(i) && j->y == i->y);
    CHECK(sup->x == i->x && bottom(sup) < top(i));
    CHECK(bottom(three) < top(sub) && three->x == sub->x);
    CHECK(i->y > a->y && sub->y > b->y && sup->y < a->y && three->y < b->y);
    CHECK(t->x >= right(x) && t->y < x->y && t->style.level == 1);
    CHECK(prime->x >= right(y) && prime->y < y->y && prime->style.level == 1);
    CHECK(one->x >= right(last) && two->x >= right(one) && one->y == two->y);
    CHECK(bottom(double_prime) < top(one) && double_prime->x == one->x);
    CHECK(a->x < b->x && b->x < eq->x && eq->x < x->x && x->x < y->x);
    CHECK(y->x < last->x && inside_box(&layout));
    return 0;
}

static const AetherMathOp *bar_between(const AetherMathLayout *layout,
                                       int32_t above, int32_t below,
                                       int32_t left, int32_t right_edge)
{
    for (size_t i = 0; i < layout->count; ++i) {
        const AetherMathOp *op = &layout->ops[i];
        if (op->kind == AETHER_MATH_STROKE && op->y == op->y2 &&
            op->y > above && op->y < below &&
            op->x <= left && op->x2 >= right_edge) {
            return op;
        }
    }
    return NULL;
}

static bool has_root_hook(const AetherMathLayout *layout,
                          const AetherMathOp *roof, int32_t body_left)
{
    for (size_t i = 0; i < layout->count; ++i) {
        const AetherMathOp *op = &layout->ops[i];
        if (op->kind == AETHER_MATH_STROKE && op->x < roof->x &&
            op->y > roof->y && op->x2 == roof->x && op->y2 == roof->y &&
            op->x2 <= body_left) {
            return true;
        }
    }
    return false;
}

static int nested_fraction_root(void)
{
    FIXTURE;
    CHECK(text(&layout, "q+\\frac{a}{\\sqrt[3]{\\frac{b}{c}}}+z") ==
          AETHER_MATH_OK);
    const AetherMathOp *q = glyph_at(&layout, 'q', 0);
    const AetherMathOp *a = glyph_at(&layout, 'a', 0);
    const AetherMathOp *b = glyph_at(&layout, 'b', 0);
    const AetherMathOp *c = glyph_at(&layout, 'c', 0);
    const AetherMathOp *degree = glyph_at(&layout, '3', 0);
    const AetherMathOp *z = glyph_at(&layout, 'z', 0);
    CHECK(q && a && b && c && degree && z);
    CHECK(q->y == layout.baseline && z->y == q->y);
    CHECK(right(q) < a->x && right(c) < z->x);
    CHECK(right(degree) <= b->x && degree->y < b->y);
    CHECK(centered(b, b, c, c));
    const AetherMathOp *outer =
        bar_between(&layout, bottom(a), top(degree), a->x, right(a));
    CHECK(outer && outer->x <= degree->x && outer->x2 >= right(c));
    const AetherMathOp *roof =
        bar_between(&layout, outer->y, top(b), b->x, right(b));
    CHECK(roof && has_root_hook(&layout, roof, b->x));
    CHECK(bar_between(&layout, bottom(b), top(c), c->x, right(c)));
    CHECK(inside_box(&layout));
    return 0;
}

static int nested_scripts(void)
{
    FIXTURE;
    CHECK(text(&layout, "x_{i^2}^{j_k}") == AETHER_MATH_OK);
    const AetherMathOp *x = glyph_at(&layout, 'x', 0);
    const AetherMathOp *i = glyph_at(&layout, 'i', 0);
    const AetherMathOp *two = glyph_at(&layout, '2', 0);
    const AetherMathOp *j = glyph_at(&layout, 'j', 0);
    const AetherMathOp *k = glyph_at(&layout, 'k', 0);
    CHECK(x && i && two && j && k);
    CHECK(x->style.level == 0 && i->style.level == 1 && j->style.level == 1);
    CHECK(two->style.level == 2 && k->style.level == 2);
    CHECK(i->x == j->x && i->x >= right(x));
    CHECK(two->x >= right(i) && two->y < i->y);
    CHECK(k->x >= right(j) && k->y > j->y);
    CHECK(i->y > x->y && j->y < x->y && bottom(k) < top(two));
    CHECK(inside_box(&layout));
    return 0;
}

static int operator_limits(void)
{
    FIXTURE;
    CHECK(text(&layout, "\\sum_{ijk}^{n}x") == AETHER_MATH_OK);
    const AetherMathOp *sum = glyph_at(&layout, 0x2211, 0);
    const AetherMathOp *i = glyph_at(&layout, 'i', 0);
    const AetherMathOp *k = glyph_at(&layout, 'k', 0);
    const AetherMathOp *n = glyph_at(&layout, 'n', 0);
    const AetherMathOp *x = glyph_at(&layout, 'x', 0);
    CHECK(sum && i && k && n && x);
    CHECK(sum->y == x->y && sum->y == layout.baseline);
    CHECK(bottom(n) < top(sum) && bottom(sum) < top(i));
    CHECK(centered(sum, sum, i, k) && centered(sum, sum, n, n));
    CHECK(x->x >= right(k) && inside_box(&layout));

    CHECK(text(&layout, "\\sum\\nolimits_{ijk}^{n}x") == AETHER_MATH_OK);
    sum = glyph_at(&layout, 0x2211, 0);
    i = glyph_at(&layout, 'i', 0);
    n = glyph_at(&layout, 'n', 0);
    CHECK(sum && i && n);
    CHECK(right(sum) <= i->x && i->x == n->x);
    CHECK(n->y < sum->y && sum->y < i->y && inside_box(&layout));
    return 0;
}

static bool enclosure_side(const AetherMathLayout *layout, int32_t edge,
                           bool left, int32_t top_edge, int32_t bottom_edge)
{
    bool above = false, below = false;
    for (size_t i = 0; i < layout->count; ++i) {
        const AetherMathOp *op = &layout->ops[i];
        if (op->kind != AETHER_MATH_STROKE ||
            (left ? (op->x >= edge || op->x2 >= edge) :
                    (op->x <= edge || op->x2 <= edge))) {
            continue;
        }
        above |= op->y < top_edge || op->y2 < top_edge;
        below |= op->y > bottom_edge || op->y2 > bottom_edge;
    }
    return above && below;
}

static int scalable_delimiters(void)
{
    FIXTURE;
    CHECK(text(&layout, "|x|") == AETHER_MATH_OK);
    const int32_t plain_height = layout.height;
    CHECK(text(&layout, "\\left|\\frac{a}{b}\\right|") == AETHER_MATH_OK);
    const AetherMathOp *a = glyph_at(&layout, 'a', 0);
    const AetherMathOp *b = glyph_at(&layout, 'b', 0);
    CHECK(a && b && layout.height > plain_height);
    CHECK(enclosure_side(&layout, a->x, true, top(a), bottom(b)));
    CHECK(enclosure_side(&layout, right(b), false, top(a), bottom(b)));
    CHECK(inside_box(&layout));
    return 0;
}

static int arrays(void)
{
    FIXTURE;
    CHECK(text(&layout, "\\begin{matrix}i&abc\\\\W&d\\end{matrix}") ==
          AETHER_MATH_OK);
    const AetherMathOp *i = glyph_at(&layout, 'i', 0);
    const AetherMathOp *a = glyph_at(&layout, 'a', 0);
    const AetherMathOp *c = glyph_at(&layout, 'c', 0);
    const AetherMathOp *w = glyph_at(&layout, 'W', 0);
    const AetherMathOp *d = glyph_at(&layout, 'd', 0);
    CHECK(i && a && c && w && d);
    CHECK(i->y == a->y && i->y == c->y && w->y == d->y);
    CHECK(bottom(i) < top(w) && right(w) < a->x);
    CHECK(centered(i, i, w, w) && centered(a, c, d, d));
    CHECK(inside_box(&layout));

    CHECK(text(&layout, "\\begin{aligned}a&=b\\\\xyz&=c\\end{aligned}") ==
          AETHER_MATH_OK);
    a = glyph_at(&layout, 'a', 0);
    const AetherMathOp *z = glyph_at(&layout, 'z', 0);
    const AetherMathOp *eq1 = glyph_at(&layout, '=', 0);
    const AetherMathOp *eq2 = glyph_at(&layout, '=', 1);
    CHECK(a && z && eq1 && eq2);
    CHECK(a->y == eq1->y && z->y == eq2->y && bottom(eq1) < top(eq2));
    CHECK(right(a) == right(z) && right(a) <= eq1->x && eq1->x == eq2->x);
    CHECK(inside_box(&layout));

    CHECK(text(&layout, "\\begin{cases}i&abc\\\\W&d\\end{cases}") ==
          AETHER_MATH_OK);
    i = glyph_at(&layout, 'i', 0);
    a = glyph_at(&layout, 'a', 0);
    c = glyph_at(&layout, 'c', 0);
    w = glyph_at(&layout, 'W', 0);
    d = glyph_at(&layout, 'd', 0);
    CHECK(i && a && c && w && d);
    CHECK(i->y == a->y && w->y == d->y && bottom(i) < top(w));
    CHECK(i->x == w->x && a->x == d->x && right(w) < a->x);
    CHECK(enclosure_side(&layout, i->x, true, top(i), bottom(w)));
    CHECK(!enclosure_side(&layout, right(c), false, top(i), bottom(w)));
    CHECK(inside_box(&layout));
    return 0;
}

static bool cleared(const AetherMathLayout *layout)
{
    return !layout->count && !layout->width && !layout->height &&
           !layout->baseline;
}

static int errors(void)
{
    FIXTURE;
    CHECK(text(&layout, "x") == AETHER_MATH_OK && layout.count == 1);
    CHECK(text(&layout, "x+\\unsupported") == AETHER_MATH_UNSUPPORTED);
    CHECK(cleared(&layout) && layout.error_offset == 2);
    const char unclosed[] = "x_{ij";
    CHECK(text(&layout, unclosed) == AETHER_MATH_SYNTAX);
    CHECK(cleared(&layout) && layout.error_offset == sizeof(unclosed) - 1);
    CHECK(text(&layout, "x^2^3") == AETHER_MATH_SYNTAX && cleared(&layout));
    CHECK(text(&layout, "\\frac{a}") == AETHER_MATH_SYNTAX && cleared(&layout));
    CHECK(text(&layout, "\\left(x") == AETHER_MATH_SYNTAX && cleared(&layout));
    CHECK(text(&layout, "\\begin{matrix}a\\end{cases}") == AETHER_MATH_SYNTAX);
    CHECK(cleared(&layout));
    CHECK(text(&layout, "") == AETHER_MATH_OK && cleared(&layout));
    return 0;
}

static int bounds(void)
{
    FIXTURE;
    const char slice[] = {'x', '+', 'y'};
    layout.capacity = 2;
    ops[2].glyph = 0xdead;
    CHECK(aether_markdown_math_layout(slice, sizeof(slice), measure, NULL,
                                       &layout) == AETHER_MATH_CAPACITY);
    CHECK(cleared(&layout) && ops[2].glyph == 0xdead);
    layout.capacity = 3;
    CHECK(aether_markdown_math_layout(slice, sizeof(slice), measure, NULL,
                                       &layout) == AETHER_MATH_OK);
    CHECK(layout.count == 3 && glyph_at(&layout, 'y', 0));

    char input[4097];
    memset(input, ' ', sizeof(input));
    input[4095] = 'x';
    CHECK(aether_markdown_math_layout(input, sizeof(input) - 1, measure, NULL,
                                       &layout) == AETHER_MATH_OK);
    CHECK(layout.count == 1 && glyph_at(&layout, 'x', 0));
    CHECK(aether_markdown_math_layout(input, sizeof(input), measure, NULL,
                                       &layout) == AETHER_MATH_LIMIT);
    CHECK(cleared(&layout));

    char nested[52];
    memset(nested, '{', 25);
    nested[25] = 'x';
    memset(nested + 26, '}', 25);
    CHECK(aether_markdown_math_layout(nested + 1, 49, measure, NULL,
                                       &layout) == AETHER_MATH_OK);
    CHECK(layout.count == 1 && glyph_at(&layout, 'x', 0));
    CHECK(aether_markdown_math_layout(nested, 51, measure, NULL,
                                       &layout) == AETHER_MATH_LIMIT);
    CHECK(cleared(&layout));

    layout.capacity = sizeof(ops) / sizeof(*ops);
    CHECK(text(&layout, "\\begin{matrix}a&a&a&a&a&a&a&a&a&a&a&a&a&a&a&a&a"
                        "\\end{matrix}") == AETHER_MATH_LIMIT);
    CHECK(cleared(&layout));
    CHECK(text(&layout, "\\begin{matrix}a\\\\a\\\\a\\\\a\\\\a\\\\a\\\\a\\\\a"
                        "\\\\a\\\\a\\\\a\\\\a\\\\a\\\\a\\\\a\\\\a\\\\a"
                        "\\end{matrix}") == AETHER_MATH_LIMIT);
    CHECK(cleared(&layout));
    return 0;
}

static int utf8(void)
{
    FIXTURE;
    CHECK(text(&layout, "\xce\xb1+\xe2\x88\x9e+\xf0\x9d\x91\xa5") ==
          AETHER_MATH_OK);
    const AetherMathOp *alpha = glyph_at(&layout, 0x03b1, 0);
    const AetherMathOp *infinity = glyph_at(&layout, 0x221e, 0);
    const AetherMathOp *x = glyph_at(&layout, 0x1d465, 0);
    CHECK(alpha && infinity && x);
    CHECK(right(alpha) < infinity->x && right(infinity) < x->x);
    CHECK(alpha->y == layout.baseline && x->y == alpha->y);
    CHECK(text(&layout, "\\alpha\\leq\\infty") == AETHER_MATH_OK);
    CHECK(glyph_at(&layout, 0x03b1, 0) && glyph_at(&layout, 0x2264, 0) &&
          glyph_at(&layout, 0x221e, 0));
    CHECK(text(&layout, "\xce\xb1+\xf0\x9d") == AETHER_MATH_SYNTAX);
    CHECK(cleared(&layout) && layout.error_offset == 3);
    CHECK(text(&layout, "\xc0\xaf") == AETHER_MATH_SYNTAX && cleared(&layout));
    CHECK(text(&layout, "\xed\xa0\x80") == AETHER_MATH_SYNTAX && cleared(&layout));
    return 0;
}

int main(void)
{
    return reference() || nested_fraction_root() || nested_scripts() ||
           operator_limits() || scalable_delimiters() || arrays() ||
           errors() || bounds() || utf8();
}
