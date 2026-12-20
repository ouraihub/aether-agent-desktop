#ifndef AETHER_MD_INLINE_PRIVATE_H
#define AETHER_MD_INLINE_PRIVATE_H

#include "aether/markdown/inline.h"

/* Style activation edges are attached to source bytes before projection. */
enum {
    MD_STYLE_MASK = (AETHER_MD_HIGHLIGHT << 1) - 1,
    MD_HIDDEN = 1 << 6,
    MD_LITERAL = 1 << 7,
    MD_PROTECTED = 1 << 8,
    MD_ESCAPED = 1 << 9
};

typedef struct MdPair {
    uint16_t first, body, end, last;
    unsigned style;
} MdPair;

bool aether_md_ascii_punct(unsigned char ch);
bool aether_md_unicode_punct(uint32_t cp);
size_t aether_md_prose_start(const char *source, size_t first, size_t last);

struct AetherMdInline {
    const char *source;
    size_t size, count;
    MdPair *pairs;
    uint16_t *cells;
};

#endif
