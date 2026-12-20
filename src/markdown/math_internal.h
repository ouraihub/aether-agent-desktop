#ifndef AETHER_MARKDOWN_MATH_INTERNAL_H
#define AETHER_MARKDOWN_MATH_INTERNAL_H

#include "aether/markdown/math.h"

#define MATH_MAX_DEPTH 24U
#define MATH_MAX_ARRAY 16U

typedef struct MathParser {
    const char *source, *cursor, *end, *token;
    AetherMathMeasure measure;
    void *context;
    AetherMathLayout *layout;
    AetherMathResult error;
    unsigned depth;
    bool explicit_font;
} MathParser;

typedef struct MathBox {
    size_t first, last; /* Half-open range of drawing operations. */
    int32_t width, up, down;
} MathBox;

typedef enum MathStop {
    MATH_STOP_BRACE = 1,
    MATH_STOP_BRACKET = 2,
    MATH_STOP_RIGHT = 4,
    MATH_STOP_ARRAY = 8 /* &, \\ or \end */
} MathStop;

void math_fail(MathParser *p, AetherMathResult error);
void math_space(MathParser *p);
bool math_take(MathParser *p, const char *literal);
bool math_name(MathParser *p, const char **name, size_t *length);
MathBox math_sequence(MathParser *p, AetherMathStyle style, unsigned stops);
uint32_t math_symbol(const char *name, size_t length);

MathBox math_empty(const MathParser *p);
AetherMathStyle math_smaller(AetherMathStyle style);
int32_t math_em(MathParser *p, AetherMathStyle style);
MathBox math_glyph(MathParser *p, uint32_t glyph, AetherMathStyle style);
void math_shift(MathParser *p, MathBox box, int32_t dx, int32_t dy);
void math_append(MathParser *p, MathBox *row, MathBox item, int32_t gap);
MathBox math_fraction(MathParser *p, MathBox top, MathBox bottom,
                      AetherMathStyle style, bool bar);
MathBox math_root(MathParser *p, MathBox index, MathBox body,
                  AetherMathStyle style);
MathBox math_scripts(MathParser *p, MathBox base, MathBox upper, MathBox lower,
                     AetherMathStyle style, bool limits);
MathBox math_delimit(MathParser *p, MathBox body, uint32_t left, uint32_t right,
                     AetherMathStyle style);
/* Called after \begin and its name were consumed; consumes matching \end. */
MathBox math_array(MathParser *p, const char *name, size_t length,
                   AetherMathStyle style);

typedef struct MathToken {
    const char *text;
    size_t length;
} MathToken;

bool math_equals(MathToken token, const char *literal);
void math_fail_at(MathParser *p, const char *at, AetherMathResult error);
bool math_enter(MathParser *p, const char *at);
uint32_t math_codepoint(MathParser *p);
MathToken math_control(MathParser *p);
MathBox math_text(MathParser *p, AetherMathStyle style);
uint32_t math_fence(MathParser *p);

#endif
