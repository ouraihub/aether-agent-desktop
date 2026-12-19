#include "aether/markdown/document.h"

#include <string.h>

static bool space(char ch)
{
    return ch == ' ' || ch == '\t';
}

static const char *line_end(const char *first, const char *end)
{
    const char *lf = memchr(first, '\n', (size_t)(end - first));
    return lf ? lf : end;
}

static const char *after_line(const char *last, const char *end)
{
    return last < end ? last + 1 : end;
}

static AetherMarkdownTableSpan trim(AetherMarkdownTableSpan span)
{
    while (span.first < span.last && space(*span.first)) {
        ++span.first;
    }
    if (span.first < span.last && span.last[-1] == '\r') {
        --span.last;
    }
    while (span.first < span.last && space(span.last[-1])) {
        --span.last;
    }
    return span;
}

static const char *indent(const char *first, const char *last)
{
    const char *p = first;
    while (p < last && p - first < 4 && *p == ' ') {
        ++p;
    }
    return p;
}

static const char *fence_run(const char *first, const char *last)
{
    if (first == last || (*first != '`' && *first != '~')) {
        return first;
    }
    const char *p = first + 1;
    while (p < last && *p == *first) {
        ++p;
    }
    return p;
}

bool aether_markdown_fenced_block(
    const char *first, const char *end, AetherMarkdownFence *fence)
{
    const char *last = line_end(first, end);
    const char *start = indent(first, last);
    const char *run = fence_run(start, last);
    ptrdiff_t width = run - start;
    if (start - first >= 4 || width < 3 ||
        (*start == '`' && memchr(run, '`', (size_t)(last - run)))) {
        return false;
    }
    AetherMarkdownTableSpan info = trim((AetherMarkdownTableSpan){run, last});
    bool mermaid = info.last - info.first == 7 &&
        !memcmp(info.first, "mermaid", 7);
    const char *body = after_line(last, end);
    for (const char *line = body; line < end;) {
        last = line_end(line, end);
        const char *next = after_line(last, end);
        const char *marker = indent(line, last);
        const char *suffix = fence_run(marker, last);
        if (marker - line < 4 && suffix - marker >= width &&
            *marker == *start) {
            AetherMarkdownTableSpan tail =
                trim((AetherMarkdownTableSpan){suffix, last});
            if (tail.first == tail.last) {
                *fence = (AetherMarkdownFence){body, line, next, mermaid};
                return true;
            }
        }
        line = next;
    }
    *fence = (AetherMarkdownFence){body, end, end, mermaid};
    return true;
}

static bool block_marker(const char *first, const char *last)
{
    if (*first == '>' || fence_run(first, last) - first >= 3 ||
        (last - first > 1 && strchr("-+*", *first) && space(first[1]))) {
        return true;
    }
    const char *p = first;
    while (p < last && *p == '#') {
        ++p;
    }
    if (p > first && p - first <= 6 && (p == last || space(*p))) {
        return true;
    }
    p = first;
    while (p < last && *p >= '0' && *p <= '9') {
        ++p;
    }
    return p > first && last - p >= 2 && (*p == '.' || *p == ')') &&
        space(p[1]);
}

size_t aether_markdown_table_row(const char *line, size_t length,
    AetherMarkdownTableSpan cells[AETHER_MARKDOWN_TABLE_COLUMNS])
{
    AetherMarkdownTableSpan content =
        trim((AetherMarkdownTableSpan){line, line + length});
    const char *cursor = content.first;
    if (cursor == content.last || cursor - line >= 4 ||
        memchr(line, '\t', (size_t)(cursor - line)) ||
        block_marker(cursor, content.last) ||
        aether_markdown_block_kind(cursor, (size_t)(content.last - cursor)) ==
            AETHER_MARKDOWN_BLOCK_FOOTNOTE) {
        return 0;
    }
    bool pipe = *cursor == '|';
    cursor += pipe;
    const char *start = cursor;
    size_t count = 0;
    while (cursor < content.last) {
        if (*cursor == '\\' && cursor + 1 < content.last) {
            cursor += 2;
        } else if (*cursor == '|') {
            if (count == AETHER_MARKDOWN_TABLE_COLUMNS) {
                return 0;
            }
            pipe = true;
            cells[count++] = trim((AetherMarkdownTableSpan){start, cursor});
            start = ++cursor;
        } else {
            ++cursor;
        }
    }
    if (start < cursor && pipe) {
        if (count == AETHER_MARKDOWN_TABLE_COLUMNS) {
            return 0;
        }
        cells[count++] = trim((AetherMarkdownTableSpan){start, cursor});
    }
    return count;
}

static bool alignment(AetherMarkdownTableSpan cell,
                      AetherMarkdownTableAlignment *out)
{
    bool left = cell.first < cell.last && *cell.first == ':';
    bool right = cell.first < cell.last && cell.last[-1] == ':';
    if (cell.last - cell.first <= left + right) {
        return false;
    }
    for (const char *p = cell.first + left; p < cell.last - right; ++p) {
        if (*p != '-') {
            return false;
        }
    }
    *out = right ? (left ? AETHER_MARKDOWN_TABLE_CENTER :
                           AETHER_MARKDOWN_TABLE_RIGHT) :
                   AETHER_MARKDOWN_TABLE_LEFT;
    return true;
}

bool aether_markdown_table_block(
    const char *first, const char *end, AetherMarkdownTableBlock *block)
{
    const char *last = line_end(first, end);
    AetherMarkdownTableSpan cells[AETHER_MARKDOWN_TABLE_COLUMNS];
    size_t columns = aether_markdown_table_row(first, (size_t)(last - first),
                                               cells);
    const char *rule = after_line(last, end);
    if (!columns || rule == end) {
        return false;
    }
    last = line_end(rule, end);
    if (aether_markdown_table_row(rule, (size_t)(last - rule), cells) !=
        columns) {
        return false;
    }
    AetherMarkdownTableBlock result = {.rows = 1, .columns = columns};
    for (size_t column = 0; column < columns; ++column) {
        if (!alignment(cells[column], &result.alignment[column])) {
            return false;
        }
    }
    result.after = after_line(last, end);
    while (result.after < end) {
        const char *line = result.after;
        last = line_end(line, end);
        if (aether_markdown_table_row(line, (size_t)(last - line), cells) !=
            columns) {
            break;
        }
        ++result.rows;
        result.after = after_line(last, end);
    }
    *block = result;
    return true;
}
