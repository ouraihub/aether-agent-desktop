#ifndef AETHER_MARKDOWN_INLINE_H
#define AETHER_MARKDOWN_INLINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* CommonMark emphasis and code, GFM strike, and explicit product extensions. */
typedef enum AetherMdStyle {
    AETHER_MD_CLEAR = 0,
    AETHER_MD_BOLD = 1 << 0,
    AETHER_MD_ITALIC = 1 << 1,
    AETHER_MD_UNDERLINE = 1 << 2,
    AETHER_MD_STRIKE = 1 << 3,
    AETHER_MD_CODE = 1 << 4,
    AETHER_MD_HIGHLIGHT = 1 << 5
} AetherMdStyle;

typedef struct AetherMdInline AetherMdInline;

typedef struct AetherMdFormatState {
    unsigned active;
    unsigned available;
    bool clear;
} AetherMdFormatState;

typedef struct AetherMdEdit {
    size_t first, last; /* Original UTF-8 byte range to replace. */
    size_t selection_first, selection_last; /* Bytes relative to replacement. */
} AetherMdEdit;

/* Synchronous; source is borrowed unchanged until free. UTF-8, NUL-terminated,
 * bounded by AETHER_MARKDOWN_BYTES. NULL on allocation or size failure. No UI,
 * IO, global mutable state or callbacks. Independent models may run in parallel. */
AetherMdInline *aether_md_inline_parse(const char *source);
void aether_md_inline_free(AetherMdInline *model);

/* Source offset is a UTF-8 byte index; false means an inline delimiter/escape
 * to omit in the rich view. The source itself is never rewritten by parsing. */
bool aether_md_inline_glyph(const AetherMdInline *model, size_t offset,
                           unsigned *styles);

/* Only nonempty, single-line UTF-8 boundary selections are editable. Zero
 * state denotes an unavailable command; mixed selections are not all active. */
AetherMdFormatState aether_md_format_state(const AetherMdInline *model,
                                           size_t first, size_t last);

/* Plans one edit in caller-owned storage. False means unavailable or no valid
 * lossless representation, capacity failure, or allocation failure. Outputs
 * are usable only on success. The model and original text remain unchanged. */
bool aether_md_inline_edit(const AetherMdInline *model, size_t first, size_t last,
                           AetherMdStyle style, char *out, size_t capacity,
                           AetherMdEdit *edit);
#endif
