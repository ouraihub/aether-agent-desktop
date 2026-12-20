#include "math_internal.h"

static int32_t max(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

MathBox math_empty(const MathParser *p)
{
    size_t n = p->layout->count;
    return (MathBox){n, n, 0, 0, 0};
}

AetherMathStyle math_smaller(AetherMathStyle style)
{
    if (style.level < 2) {
        ++style.level;
    }
    return style;
}

int32_t math_em(MathParser *p, AetherMathStyle style)
{
    return p->measure(p->context, 0, style).em;
}

static void push(MathParser *p, AetherMathOp op)
{
    if (p->error != AETHER_MATH_OK) {
        return;
    }
    if (p->layout->count == p->layout->capacity) {
        math_fail_at(p, p->token, AETHER_MATH_CAPACITY);
        return;
    }
    p->layout->ops[p->layout->count++] = op;
}

MathBox math_glyph(MathParser *p, uint32_t glyph, AetherMathStyle style)
{
    MathBox box = math_empty(p);
    if (p->error == AETHER_MATH_OK) {
        AetherMathMetrics m = p->measure(p->context, glyph, style);
        push(p, (AetherMathOp){.kind = AETHER_MATH_GLYPH, .glyph = glyph,
                               .style = style});
        box = (MathBox){box.first, p->layout->count, m.width,
                        m.ascent, m.descent};
    }
    return box;
}

void math_shift(MathParser *p, MathBox box, int32_t dx, int32_t dy)
{
    for (size_t i = box.first; i < box.last; ++i) {
        AetherMathOp *op = &p->layout->ops[i];
        op->x += dx;
        op->y += dy;
        if (op->kind == AETHER_MATH_STROKE) {
            op->x2 += dx;
            op->y2 += dy;
        }
    }
}

void math_append(MathParser *p, MathBox *row, MathBox item, int32_t gap)
{
    int32_t offset = row->width + gap;
    math_shift(p, item, offset, 0);
    row->width = offset + item.width;
    row->up = max(row->up, item.up);
    row->down = max(row->down, item.down);
    row->last = item.last;
}

static void stroke(MathParser *p, int32_t x, int32_t y, int32_t x2,
                   int32_t y2, int32_t weight)
{
    push(p, (AetherMathOp){.kind = AETHER_MATH_STROKE, .x = x, .y = y,
                           .x2 = x2, .y2 = y2, .weight = weight});
}

MathBox math_fraction(MathParser *p, MathBox top, MathBox bottom,
                      AetherMathStyle style, bool bar)
{
    int32_t em = math_em(p, style);
    int32_t weight = max(1, em / 18);
    int32_t axis = -em / 4;
    int32_t gap = max(2, em / 7);
    int32_t width = max(top.width, bottom.width) + 2 * gap;
    int32_t ty = axis - gap - top.down;
    int32_t by = axis + gap + bottom.up;
    math_shift(p, top, (width - top.width) / 2, ty);
    math_shift(p, bottom, (width - bottom.width) / 2, by);
    if (bar) {
        stroke(p, 0, axis, width - 1, axis, weight);
    }
    return (MathBox){top.first, p->layout->count, width,
                     top.up - ty, max(0, by + bottom.down)};
}

MathBox math_root(MathParser *p, MathBox index, MathBox body,
                  AetherMathStyle style)
{
    int32_t em = math_em(p, style);
    int32_t gap = max(2, em / 9);
    int32_t weight = max(1, em / 17);
    int32_t hook = max(5, em / 2);
    int32_t offset = max(0, index.width - hook / 2);
    int32_t top = -body.up - gap;
    int32_t bottom = max(0, body.down - weight);
    int32_t width = offset + hook + body.width + gap;
    int32_t iy = top + em / 3 - index.down;
    math_shift(p, index, 0, iy);
    math_shift(p, body, offset + hook, 0);
    stroke(p, offset, bottom - hook / 2, offset + hook / 4,
           bottom - 3 * hook / 5, weight);
    stroke(p, offset + hook / 4, bottom - 3 * hook / 5,
           offset + hook / 2, bottom, weight);
    stroke(p, offset + hook / 2, bottom, offset + hook, top, weight);
    stroke(p, offset + hook, top, width - 1, top, weight);
    return (MathBox){index.first, p->layout->count, width,
                     max(weight - top, index.up - iy), body.down};
}

static bool present(MathBox box)
{
    return box.first != box.last || box.width || box.up || box.down;
}

MathBox math_scripts(MathParser *p, MathBox base, MathBox upper, MathBox lower,
                     AetherMathStyle style, bool limits)
{
    bool has_upper = present(upper), has_lower = present(lower);
    if (!has_upper && !has_lower) {
        return base;
    }
    int32_t em = math_em(p, style);
    int32_t gap = max(1, em / 10);
    int32_t width = max(upper.width, lower.width);
    int32_t ty, by, tx, bx;
    if (limits) {
        width = max(width, base.width);
        math_shift(p, base, (width - base.width) / 2, 0);
        tx = (width - upper.width) / 2;
        bx = (width - lower.width) / 2;
        ty = -base.up - gap - upper.down;
        by = base.down + gap + lower.up;
    } else {
        tx = bx = base.width + gap;
        width += tx;
        ty = -max(em / 2, base.up - em / 4) - upper.down;
        by = max(em / 6, base.down) + lower.up / 2;
        if (has_upper && has_lower) {
            by = max(by, ty + upper.down + lower.up + gap);
        }
    }
    if (has_upper) {
        math_shift(p, upper, tx, ty);
        base.up = max(base.up, upper.up - ty);
    }
    if (has_lower) {
        math_shift(p, lower, bx, by);
        base.down = max(base.down, by + lower.down);
    }
    base.width = width;
    base.last = p->layout->count;
    return base;
}

static int32_t delimiter_width(uint32_t glyph, int32_t em)
{
    if (!glyph) {
        return 0;
    }
    return glyph == '|' || glyph == 0x2016 ? max(3, em / 4) : max(5, em / 3);
}

static void delimiter(MathParser *p, uint32_t glyph, int32_t x, int32_t width,
                      int32_t top, int32_t bottom, int32_t weight)
{
    int32_t middle = (top + bottom) / 2;
    int32_t curve = (bottom - top) / 5;
    int32_t left = x + 1, right = x + width - 2;
    if (glyph == '|' || glyph == 0x2016) {
        int32_t center = (left + right) / 2;
        if (glyph == '|') {
            stroke(p, center, top, center, bottom, weight);
        } else {
            stroke(p, left, top, left, bottom, weight);
            stroke(p, right, top, right, bottom, weight);
        }
        return;
    }
    bool reverse = glyph == ')' || glyph == ']' || glyph == '}' ||
        glyph == 0x27e9 || glyph == 0x2309 || glyph == 0x230b;
    int32_t outer = reverse ? right : left, inner = reverse ? left : right;
    if (glyph == '/' || glyph == '\\') {
        int32_t from = glyph == '/' ? right : left;
        int32_t to = glyph == '/' ? left : right;
        stroke(p, from, top, to, bottom, weight);
    } else if (glyph == '(' || glyph == ')') {
        int32_t shoulder = (outer + inner) / 2;
        stroke(p, inner, top, shoulder, top + curve / 2, weight);
        stroke(p, shoulder, top + curve / 2, outer, top + curve, weight);
        stroke(p, outer, top + curve, outer, bottom - curve, weight);
        stroke(p, outer, bottom - curve, shoulder, bottom - curve / 2, weight);
        stroke(p, shoulder, bottom - curve / 2, inner, bottom, weight);
    } else if (glyph == '{' || glyph == '}') {
        int32_t center = (left + right) / 2;
        stroke(p, inner, top, center, top + curve / 2, weight);
        stroke(p, center, top + curve / 2, center, middle - curve / 2, weight);
        stroke(p, center, middle - curve / 2, outer, middle, weight);
        stroke(p, outer, middle, center, middle + curve / 2, weight);
        stroke(p, center, middle + curve / 2, center, bottom - curve / 2, weight);
        stroke(p, center, bottom - curve / 2, inner, bottom, weight);
    } else if (glyph == 0x27e8 || glyph == 0x27e9) {
        stroke(p, inner, top, outer, middle, weight);
        stroke(p, outer, middle, inner, bottom, weight);
    } else {
        stroke(p, outer, top, outer, bottom, weight);
        if (glyph != 0x230a && glyph != 0x230b) {
            stroke(p, outer, top, inner, top, weight);
        }
        if (glyph != 0x2308 && glyph != 0x2309) {
            stroke(p, outer, bottom, inner, bottom, weight);
        }
    }
}

MathBox math_delimit(MathParser *p, MathBox body, uint32_t left, uint32_t right,
                     AetherMathStyle style)
{
    if (!left && !right) {
        return body;
    }
    int32_t em = math_em(p, style);
    int32_t lw = delimiter_width(left, em), rw = delimiter_width(right, em);
    int32_t gap = max(1, em / 10);
    int32_t weight = max(1, em / 17);
    int32_t up = max(3 * em / 4, body.up + gap);
    int32_t down = max(em / 4, body.down + gap);
    math_shift(p, body, lw, 0);
    if (left) {
        delimiter(p, left, 0, lw, -up + weight, down - weight, weight);
    }
    if (right) {
        delimiter(p, right, body.width + lw, rw, -up + weight,
                  down - weight, weight);
    }
    return (MathBox){body.first, p->layout->count, body.width + lw + rw,
                    up, down};
}
