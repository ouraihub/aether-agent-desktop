#include "aether/markdown/document.h"

#include <string.h>

static const char *line_start(const char *text, const char *at)
{
    while (at > text && at[-1] != '\n') {
        --at;
    }
    return at;
}

static const char *line_end(const char *at)
{
    const char *end = strchr(at, '\n');
    return end ? end : at + strlen(at);
}

static bool blank(const char *first, const char *last)
{
    for (; first < last; ++first) {
        if (*first != ' ' && *first != '\t' && *first != '\n') {
            return false;
        }
    }
    return true;
}

static bool outside_fences(const char *text, const char *first,
                           const char *last)
{
    size_t fence_width = 0;
    char fence = 0;
    for (const char *line = text; line <= last;) {
        const char *end = line_end(line);
        const char *start = line;
        while (start < end && start - line < 4 && *start == ' ') {
            ++start;
        }
        const char *run = start;
        if (start < end && (*start == '`' || *start == '~')) {
            while (run < end && *run == *start) {
                ++run;
            }
        }
        size_t width = (size_t)(run - start);
        bool marker = start - line < 4 && width >= 3;
        if (line >= first && (fence || marker)) {
            return false;
        }
        if (marker && !fence) {
            fence = *start;
            fence_width = width;
        } else if (marker && *start == fence && width >= fence_width &&
                   blank(run, end)) {
            fence = 0;
        }
        if (!*end) {
            break;
        }
        line = end + 1;
    }
    return true;
}

bool aether_markdown_document_insert_table(
    AetherMarkdownDocument *document, int32_t first, int32_t last,
    unsigned rows, unsigned columns, int32_t *next_cursor)
{
    if (!document || !next_cursor || first < 0 || last < first ||
        !rows || rows > AETHER_MARKDOWN_TABLE_SIZE ||
        !columns || columns > AETHER_MARKDOWN_TABLE_SIZE) {
        return false;
    }
    const char *text = aether_markdown_document_text(document);
    if (!text || last > aether_markdown_document_length(text)) {
        return false;
    }
    const char *from = line_start(text,
        text + aether_markdown_document_offset(text, first));
    const char *to = text + aether_markdown_document_offset(text, last);
    if (last > first && to > from && to[-1] == '\n') {
        --to;
    }
    to = line_end(to);
    if (!outside_fences(text, from, to)) {
        return false;
    }
    bool append = !blank(from, to);
    const char *start = append ? to : from;
    bool previous = start > text &&
        !blank(line_start(text, start - 1), start - 1);
    bool following = *to && !blank(to + 1, line_end(to + 1));
    size_t prefix = append ? 2u : (size_t)previous;
    char block[7 * (AETHER_MARKDOWN_TABLE_SIZE + 1) *
                   (AETHER_MARKDOWN_TABLE_SIZE + 1)];
    char *out = block;
    for (size_t i = 0; i < prefix; ++i) {
        *out++ = '\n';
    }
    int32_t caret = 0;
    for (unsigned row = 0; row <= rows; ++row) {
        if (row) {
            *out++ = '\n';
        }
        *out++ = '|';
        if (row == (rows == 1 ? 0u : 2u)) {
            caret = (int32_t)(out - block) + 1;
        }
        const char *cell = row == 1 ? " --- |" : "  |";
        size_t width = row == 1 ? 6u : 3u;
        for (unsigned col = 0; col < columns; ++col) {
            memcpy(out, cell, width);
            out += width;
        }
    }
    if (following) {
        *out++ = '\n';
    }
    *out = '\0';
    int32_t length = aether_markdown_document_length(text);
    int32_t base = length - aether_markdown_document_length(start);
    int32_t end = length - aether_markdown_document_length(to);
    if (!aether_markdown_document_replace(document, base, end, block)) {
        return false;
    }
    *next_cursor = base + caret;
    AetherMarkdownRevision *revision = &document->history[document->index];
    revision->anchor = revision->cursor = *next_cursor;
    return true;
}
