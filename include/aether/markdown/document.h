#ifndef AETHER_MARKDOWN_DOCUMENT_H
#define AETHER_MARKDOWN_DOCUMENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

#define AETHER_MARKDOWN_BYTES 16384
#define AETHER_MARKDOWN_DISK_BYTES (AETHER_MARKDOWN_BYTES * 4)
#define AETHER_MARKDOWN_PATH 260
#define AETHER_MARKDOWN_HISTORY 32
#define AETHER_MARKDOWN_FILES 64

typedef struct AetherMarkdownRevision {
    char *text;
    int32_t cursor;
    int32_t anchor;
} AetherMarkdownRevision;
typedef enum AetherMarkdownEncoding {
    AETHER_MARKDOWN_ENCODING_UTF8,
    AETHER_MARKDOWN_ENCODING_GBK,
    AETHER_MARKDOWN_ENCODING_GB18030,
    AETHER_MARKDOWN_ENCODING_BIG5,
    AETHER_MARKDOWN_ENCODING_SHIFT_JIS,
    AETHER_MARKDOWN_ENCODING_EUC_JP,
    AETHER_MARKDOWN_ENCODING_EUC_KR,
    AETHER_MARKDOWN_ENCODING_WINDOWS_1252,
    AETHER_MARKDOWN_ENCODING_ISO_8859_1,
    AETHER_MARKDOWN_ENCODING_UTF16_LE,
    AETHER_MARKDOWN_ENCODING_UTF16_BE,
    AETHER_MARKDOWN_ENCODING_COUNT
} AetherMarkdownEncoding;

typedef struct AetherMarkdownDocument {
    wchar_t path[AETHER_MARKDOWN_PATH];
    char baseline[AETHER_MARKDOWN_BYTES];
    unsigned char disk_baseline[AETHER_MARKDOWN_DISK_BYTES];
    size_t disk_size;
    AetherMarkdownEncoding encoding;
    AetherMarkdownEncoding saved_encoding;
    AetherMarkdownRevision history[AETHER_MARKDOWN_HISTORY];
    int index;
    int last;
    bool crlf;
    bool bom;
    bool saved_crlf;
    bool saved_bom;
    uint64_t change;
    bool recovered;
} AetherMarkdownDocument;

void aether_markdown_document_clear(AetherMarkdownDocument *document);
bool aether_markdown_document_start(
    AetherMarkdownDocument *document, const char *source, bool template_document);
const char *aether_markdown_document_text(
    const AetherMarkdownDocument *document);
bool aether_markdown_document_edit(
    AetherMarkdownDocument *document, const char *text, int32_t cursor);
bool aether_markdown_document_replace(
    AetherMarkdownDocument *document, int32_t first, int32_t last,
    const char *value);
bool aether_markdown_document_step(
    AetherMarkdownDocument *document, int direction);
bool aether_markdown_document_dirty(
    const AetherMarkdownDocument *document);
size_t aether_markdown_document_offset(const char *text, int32_t position);
int32_t aether_markdown_document_length(const char *text);
uint32_t aether_markdown_document_word_count(const char *text);
const char *aether_markdown_encoding_name(AetherMarkdownEncoding encoding);
bool aether_markdown_document_find(
    const AetherMarkdownDocument *document, const char *query,
    int32_t from, bool forward, int32_t *start, int32_t *end);

#define AETHER_MARKDOWN_TABLE_COLUMNS 32
#define AETHER_MARKDOWN_TABLE_ROWS 128

typedef enum AetherMarkdownTableAlignment {
    AETHER_MARKDOWN_TABLE_LEFT,
    AETHER_MARKDOWN_TABLE_CENTER,
    AETHER_MARKDOWN_TABLE_RIGHT
} AetherMarkdownTableAlignment;

typedef struct AetherMarkdownTableSpan {
    const char *first;
    const char *last;
} AetherMarkdownTableSpan;

typedef struct AetherMarkdownTableBlock {
    const char *after;
    size_t rows; /* Header and body, excluding the divider. */
    size_t columns;
    AetherMarkdownTableAlignment alignment[AETHER_MARKDOWN_TABLE_COLUMNS];
} AetherMarkdownTableBlock;

typedef struct AetherMarkdownFence {
    const char *body;
    const char *close; /* end if the fence is unclosed. */
    const char *after;
    bool mermaid;
} AetherMarkdownFence;

/* Pure, synchronous parsing of borrowed UTF-8 byte ranges, no I/O or state.
 * first points to a line start; end is one past the source, within the same
 * array. False leaves the output untouched. Call only at a block boundary. */
bool aether_markdown_fenced_block(
    const char *first, const char *end, AetherMarkdownFence *fence);
bool aether_markdown_table_block(
    const char *first, const char *end, AetherMarkdownTableBlock *block);
/* Split one line, excluding LF, into a caller-owned buffer of 32 spans.
 * Successful spans borrow the source and are trimmed but not unescaped.
 * Returns zero for a non-table line or too many columns; ignore the output
 * in that case. */
size_t aether_markdown_table_row(const char *line, size_t length,
    AetherMarkdownTableSpan cells[AETHER_MARKDOWN_TABLE_COLUMNS]);

typedef struct AetherMarkdownTableCell {
    int32_t first;
    int32_t last;
    int32_t row;
    int32_t column;
    int32_t columns;
} AetherMarkdownTableCell;

bool aether_markdown_document_table_cell(
    const AetherMarkdownDocument *document, int32_t cursor,
    AetherMarkdownTableCell *cell);
/* table_cursor is the header's source scalar offset; display_row skips the
 * divider, whereas the returned cell.row is the physical row in Markdown. */
bool aether_markdown_document_table_cell_at(
    const AetherMarkdownDocument *document, int32_t table_cursor,
    uint32_t display_row, uint32_t column, AetherMarkdownTableCell *cell);
/* value is Markdown cell source. Literal pipes must be escaped. Newlines
 * and edits that would escape the next cell delimiter are rejected. */
bool aether_markdown_document_table_set_cell(
    AetherMarkdownDocument *document, int32_t cursor, const char *value,
    int32_t *next_cursor);
/* Rows include the header; dimensions are 1..20. Offsets are Unicode scalars.
 * A nonblank selection is preserved and the table is appended after its last
 * affected line. Success creates one revision and returns the new caret.
 * Synchronous, no I/O; failure leaves the document and output unchanged. */
#define AETHER_MARKDOWN_TABLE_SIZE 20
bool aether_markdown_document_insert_table(
    AetherMarkdownDocument *document, int32_t first, int32_t last,
    unsigned rows, unsigned columns, int32_t *next_cursor);

typedef enum AetherMarkdownTableAction {
    AETHER_TABLE_ROW_ABOVE, AETHER_TABLE_ROW_BELOW, AETHER_TABLE_DELETE_ROW,
    AETHER_TABLE_COLUMN_BEFORE, AETHER_TABLE_COLUMN_AFTER,
    AETHER_TABLE_DELETE_COLUMN, AETHER_TABLE_COLUMN_LEFT, AETHER_TABLE_COLUMN_RIGHT,
    AETHER_TABLE_ALIGN_LEFT, AETHER_TABLE_ALIGN_CENTER, AETHER_TABLE_ALIGN_RIGHT,
    AETHER_TABLE_TRANSPOSE, AETHER_TABLE_DELETE
} AetherMarkdownTableAction;

/* Synchronous, no IO; caller serializes access. Cursor offsets are Unicode
 * scalars. A rejected edit leaves the document and output unchanged. A
 * successful edit updates the caret and makes at most one undo revision. */
bool aether_markdown_document_table_apply(
    AetherMarkdownDocument *document, int32_t cursor,
    AetherMarkdownTableAction action, int32_t *next_cursor);

typedef enum AetherMarkdownBlockKind {
    AETHER_MARKDOWN_BLOCK_TEXT,
    AETHER_MARKDOWN_BLOCK_MERMAID,
    AETHER_MARKDOWN_BLOCK_FOOTNOTE,
    AETHER_MARKDOWN_BLOCK_CALLOUT
} AetherMarkdownBlockKind;

AetherMarkdownBlockKind aether_markdown_block_kind(
    const char *line, size_t length);

#endif
