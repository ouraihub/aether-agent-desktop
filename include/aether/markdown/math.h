#ifndef AETHER_MARKDOWN_MATH_H
#define AETHER_MARKDOWN_MATH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AETHER_MATH_SOURCE_MAX 4096U

/* Geometry is in caller font units. Y grows down; layout normalizes all
 * coordinates to the top of the returned box. Glyph Y is its baseline. */
typedef enum AetherMathFont {
    AETHER_MATH_UPRIGHT,
    AETHER_MATH_ITALIC,
    AETHER_MATH_BOLD
} AetherMathFont;

typedef struct AetherMathStyle {
    uint8_t level; /* 0: base, 1: script, 2: script-script. */
    AetherMathFont font;
} AetherMathStyle;

typedef struct AetherMathMetrics {
    int32_t width, ascent, descent, em;
} AetherMathMetrics;

typedef AetherMathMetrics (*AetherMathMeasure)(void *context, uint32_t glyph,
                                              AetherMathStyle style);

typedef enum AetherMathOpKind {
    AETHER_MATH_GLYPH,
    AETHER_MATH_STROKE
} AetherMathOpKind;

typedef struct AetherMathOp {
    AetherMathOpKind kind;
    int32_t x, y, x2, y2, weight;
    uint32_t glyph;
    AetherMathStyle style;
} AetherMathOp;

typedef struct AetherMathLayout {
    AetherMathOp *ops;
    size_t capacity;
    size_t count;
    int32_t width, height, baseline;
    size_t error_offset;
} AetherMathLayout;

typedef enum AetherMathResult {
    AETHER_MATH_OK,
    AETHER_MATH_SYNTAX,
    AETHER_MATH_UNSUPPORTED,
    AETHER_MATH_LIMIT,
    AETHER_MATH_CAPACITY
} AetherMathResult;

/* Parses a non-null borrowed UTF-8 slice and writes to a non-overlapping,
 * caller-owned op buffer. On failure count and dimensions are zero; the
 * byte offset identifies the failing token. CAPACITY means the ops buffer
 * was too small; LIMIT means a formula limit was exceeded. No allocation,
 * I/O or global state. The synchronous callback returns nonnegative metrics
 * (each <= 4096, em > 0); glyph 0 requests font metrics only. Limits:
 * 4096 input bytes, 24 levels of nesting, 16 rows and columns per array. */
AetherMathResult aether_markdown_math_layout(const char *source, size_t length,
    AetherMathMeasure measure, void *context, AetherMathLayout *layout);

#endif
