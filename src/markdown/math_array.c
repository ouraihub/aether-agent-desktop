#include "math_internal.h"

#include <string.h>

typedef struct MathArray {
    MathBox cells[MATH_MAX_ARRAY][MATH_MAX_ARRAY];
    unsigned counts[MATH_MAX_ARRAY];
    unsigned rows, columns;
} MathArray;

typedef struct MathArraySpec {
    uint32_t left, right;
    const char *alignment;
    size_t alignment_size;
    bool alternating;
} MathArraySpec;

static bool equals(const char *name, size_t length, const char *literal)
{
    return strlen(literal) == length && !memcmp(name, literal, length);
}

static MathArraySpec array_spec(MathParser *p, const char *name, size_t length)
{
    static const struct {
        const char *name;
        uint32_t left, right;
    } fences[] = {
        {"matrix", 0, 0}, {"smallmatrix", 0, 0},
        {"pmatrix", '(', ')'}, {"bmatrix", '[', ']'},
        {"Bmatrix", '{', '}'}, {"vmatrix", '|', '|'},
        {"Vmatrix", 0x2016, 0x2016},
        {"gathered", 0, 0}, {"gather", 0, 0}, {"gather*", 0, 0},
        {"equation", 0, 0}, {"equation*", 0, 0},
    };
    for (size_t i = 0; i < sizeof(fences) / sizeof(fences[0]); ++i) {
        if (equals(name, length, fences[i].name)) {
            return (MathArraySpec){.left = fences[i].left,
                                   .right = fences[i].right};
        }
    }
    if (equals(name, length, "cases") || equals(name, length, "dcases")) {
        return (MathArraySpec){.left = '{', .alignment = "ll",
                               .alignment_size = 2};
    }
    if (equals(name, length, "aligned") || equals(name, length, "align") ||
        equals(name, length, "align*") || equals(name, length, "split")) {
        return (MathArraySpec){.alternating = true};
    }
    if (equals(name, length, "array")) {
        math_space(p);
        if (!math_take(p, "{")) {
            math_fail(p, AETHER_MATH_SYNTAX);
            return (MathArraySpec){0};
        }
        const char *columns = p->cursor;
        while (p->cursor != p->end && *p->cursor != '}') {
            char c = *p->cursor;
            if (c != 'l' && c != 'c' && c != 'r') {
                math_fail(p, AETHER_MATH_UNSUPPORTED);
                return (MathArraySpec){0};
            }
            ++p->cursor;
        }
        size_t count = (size_t)(p->cursor - columns);
        if (!count || !math_take(p, "}")) {
            math_fail(p, AETHER_MATH_SYNTAX);
        } else if (count > MATH_MAX_ARRAY) {
            math_fail_at(p, columns + MATH_MAX_ARRAY, AETHER_MATH_LIMIT);
        }
        return (MathArraySpec){.alignment = columns, .alignment_size = count};
    } else {
        p->cursor = name;
        math_fail(p, AETHER_MATH_UNSUPPORTED);
    }
    return (MathArraySpec){0};
}

static bool take_end(MathParser *p, const char *name, size_t length)
{
    if (!math_take(p, "\\end")) {
        return false;
    }
    const char *ending;
    size_t size;
    if (!math_name(p, &ending, &size)) {
        math_fail(p, AETHER_MATH_SYNTAX);
    } else if (size != length || memcmp(ending, name, length)) {
        p->cursor = ending;
        math_fail(p, AETHER_MATH_SYNTAX);
    }
    return true;
}

static void parse_cells(MathParser *p, MathArray *array, const char *name,
                        size_t length, AetherMathStyle style)
{
    array->rows = 1;
    while (p->error == AETHER_MATH_OK) {
        unsigned row = array->rows - 1;
        unsigned col = array->counts[row];
        if (col == MATH_MAX_ARRAY) {
            math_fail(p, AETHER_MATH_LIMIT);
            return;
        }
        array->cells[row][col] = math_sequence(p, style, MATH_STOP_ARRAY);
        if (p->error != AETHER_MATH_OK) {
            return;
        }
        ++array->counts[row];
        if (col + 1 > array->columns) {
            array->columns = col + 1;
        }
        math_space(p);
        if (math_take(p, "&")) {
            continue;
        }
        if (take_end(p, name, length)) {
            return;
        }
        if (!math_take(p, "\\\\")) {
            math_fail(p, AETHER_MATH_SYNTAX);
            return;
        }
        math_space(p);
        if (take_end(p, name, length)) {
            return;
        }
        if (array->rows == MATH_MAX_ARRAY) {
            math_fail(p, AETHER_MATH_LIMIT);
            return;
        }
        ++array->rows;
    }
}

static int32_t max(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

static int32_t column_offset(MathArraySpec spec, unsigned col, int32_t extra)
{
    char alignment = spec.alternating ? (col % 2 ? 'l' : 'r') :
        spec.alignment ? spec.alignment[col] : 'c';
    return alignment == 'l' ? 0 : alignment == 'r' ? extra : extra / 2;
}

static MathBox place_cells(MathParser *p, const MathArray *array,
                           MathArraySpec spec, AetherMathStyle style,
                           MathBox box)
{
    int32_t widths[MATH_MAX_ARRAY] = {0};
    int32_t ups[MATH_MAX_ARRAY], downs[MATH_MAX_ARRAY];
    AetherMathMetrics font = p->measure(p->context, 0, style);
    int32_t row_gap = max(2, font.em / 4);
    int32_t col_gap = max(2, font.em / 2);
    int32_t height = 0;
    for (unsigned row = 0; row < array->rows; ++row) {
        ups[row] = font.ascent;
        downs[row] = font.descent;
        for (unsigned col = 0; col < array->counts[row]; ++col) {
            MathBox cell = array->cells[row][col];
            widths[col] = max(widths[col], cell.width);
            ups[row] = max(ups[row], cell.up);
            downs[row] = max(downs[row], cell.down);
        }
        height += ups[row] + downs[row] + (row ? row_gap : 0);
    }
    int32_t columns[MATH_MAX_ARRAY];
    for (unsigned col = 0; col < array->columns; ++col) {
        if (col) {
            box.width += spec.alternating && col % 2 ? 0 : col_gap;
        }
        columns[col] = box.width;
        box.width += widths[col];
    }
    box.last = p->layout->count;
    box.up = height / 2 + font.em / 4;
    box.down = max(0, height - box.up);
    int32_t y = -box.up;
    for (unsigned row = 0; row < array->rows; ++row) {
        y += ups[row];
        for (unsigned col = 0; col < array->counts[row]; ++col) {
            MathBox cell = array->cells[row][col];
            int32_t offset = column_offset(spec, col, widths[col] - cell.width);
            math_shift(p, cell, columns[col] + offset, y);
        }
        y += downs[row] + row_gap;
    }
    return math_delimit(p, box, spec.left, spec.right, style);
}

MathBox math_array(MathParser *p, const char *name, size_t length,
                   AetherMathStyle style)
{
    MathBox box = math_empty(p);
    MathArraySpec spec = array_spec(p, name, length);
    if (p->error == AETHER_MATH_OK) {
        MathArray array = {0};
        parse_cells(p, &array, name, length, style);
        if (spec.alignment && array.columns > spec.alignment_size) {
            math_fail(p, AETHER_MATH_SYNTAX);
        }
        if (p->error == AETHER_MATH_OK) {
            p->token = name;
            return place_cells(p, &array, spec, style, box);
        }
    }
    return box;
}
