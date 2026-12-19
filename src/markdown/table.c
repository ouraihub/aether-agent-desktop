#include "aether/markdown/document.h"

#include <string.h>

typedef AetherMarkdownTableSpan Cell;

typedef struct Table {
    Cell lines[AETHER_MARKDOWN_TABLE_ROWS + 1];
    size_t row_count;
    size_t columns;
    size_t active_row;
    size_t active_column;
} Table;

typedef struct Change {
    size_t row_at;
    size_t column_at;
    size_t swap_column;
    int row_delta;
    int column_delta;
    bool transpose;
} Change;

static Cell line_at(const char *first, const char *end)
{
    const char *next = memchr(first, '\n', (size_t)(end - first));
    return (Cell){first, next ? next : end};
}

static size_t split_cells(Cell line, Cell *cells)
{
    return aether_markdown_table_row(line.first,
        (size_t)(line.last - line.first), cells);
}

static size_t scalar_position(const char *first, const char *last)
{
    size_t count = 0;
    while (first < last) {
        count += ((unsigned char)*first & 0xc0) != 0x80;
        ++first;
    }
    return count;
}

static bool load_table(const char *first, const char *at,
                       const AetherMarkdownTableBlock *block, Table *table)
{
    if (block->rows > AETHER_MARKDOWN_TABLE_ROWS) {
        return false;
    }
    table->row_count = block->rows + 1;
    table->columns = block->columns;
    const char *line = first;
    for (size_t row = 0; row < table->row_count; ++row) {
        Cell span = line_at(line, block->after);
        table->lines[row] = span;
        if (span.first <= at && at <= span.last) {
            Cell cells[AETHER_MARKDOWN_TABLE_COLUMNS];
            (void)split_cells(span, cells);
            table->active_row = row;
            table->active_column = 0;
            while (table->active_column + 1 < table->columns &&
                   at > cells[table->active_column].last) {
                ++table->active_column;
            }
        }
        line = span.last + (span.last < block->after);
    }
    return true;
}

static bool locate(const char *text, int32_t cursor, Table *table)
{
    if (cursor < 0 || cursor > aether_markdown_document_length(text)) {
        return false;
    }
    const char *at = text + aether_markdown_document_offset(text, cursor);
    const char *end = at + strlen(at);
    /* Most caret updates are on prose. Only seek block context for pipe rows. */
    const char *line = at;
    while (line > text && line[-1] != '\n') {
        --line;
    }
    Cell candidate[AETHER_MARKDOWN_TABLE_COLUMNS];
    if (!split_cells(line_at(line, end), candidate)) {
        return false;
    }
    for (const char *first = text; first <= line;) {
        AetherMarkdownFence fence;
        AetherMarkdownTableBlock block;
        if (aether_markdown_fenced_block(first, end, &fence)) {
            first = fence.after;
        } else if (aether_markdown_table_block(first, end, &block)) {
            if (line < block.after) {
                return load_table(first, at, &block, table);
            }
            first = block.after;
        } else {
            Cell span = line_at(first, end);
            first = span.last + (span.last < end);
        }
    }
    return false;
}

static bool append(char *output, size_t *used, const char *value, size_t size)
{
    if (size >= AETHER_MARKDOWN_BYTES - *used) {
        return false;
    }
    memcpy(output + *used, value, size);
    *used += size;
    return true;
}

static size_t map_index(size_t index, size_t at, int delta)
{
    if (delta > 0) {
        return index == at ? SIZE_MAX : index - (index > at);
    }
    return index + (delta < 0 && index >= at);
}

static size_t source_column(size_t column, Change change)
{
    if (change.swap_column != SIZE_MAX) {
        if (column == change.column_at) {
            return change.swap_column;
        }
        if (column == change.swap_column) {
            return change.column_at;
        }
    }
    return map_index(column, change.column_at, change.column_delta);
}

static size_t physical_row(size_t logical)
{
    return logical == 0 ? 0 : logical + 1;
}

static bool rewrite(AetherMarkdownDocument *document, const Table *table,
                    Change change, int32_t *next_cursor)
{
    const size_t source_rows = table->row_count - 1;
    const size_t rows = change.transpose ? table->columns :
        (size_t)((int)source_rows + change.row_delta);
    const size_t columns = change.transpose ? source_rows :
        (size_t)((int)table->columns + change.column_delta);
    const size_t logical = table->active_row > 1 ? table->active_row - 1 : 0;
    size_t target_row = change.row_delta ? change.row_at : logical;
    size_t target_col = change.column_delta ? change.column_at :
        change.swap_column != SIZE_MAX ? change.swap_column : table->active_column;
    if (change.transpose) {
        target_row = table->active_column;
        target_col = logical;
    }
    size_t target = physical_row(target_row < rows ? target_row : rows - 1);
    target_col = target_col < columns ? target_col : columns - 1;
    char output[AETHER_MARKDOWN_BYTES];
    size_t used = 0, caret = 0;
    for (size_t r = 0; r <= rows; ++r) {
        if (!append(output, &used, r ? "\n|" : "|", r ? 2 : 1)) {
            return false;
        }
        size_t sr = r == 1 ? SIZE_MAX :
            map_index(r > 1 ? r - 1 : 0, change.row_at, change.row_delta);
        Cell values[AETHER_MARKDOWN_TABLE_COLUMNS];
        if (!change.transpose && (r == 1 || sr != SIZE_MAX)) {
            (void)split_cells(table->lines[r == 1 ? 1 : physical_row(sr)], values);
        }
        for (size_t c = 0; c < columns; ++c) {
            static const char rule[] = "---";
            static const char blank[] = "";
            const char *fallback = r == 1 ? rule : blank;
            Cell value = {fallback, fallback + (r == 1 ? 3 : 0)};
            size_t sc = source_column(c, change);
            if (change.transpose && r != 1) {
                (void)split_cells(table->lines[physical_row(c)], values);
                value = values[r > 1 ? r - 1 : 0];
            } else if (!change.transpose && sc != SIZE_MAX &&
                       (r == 1 || sr != SIZE_MAX)) {
                value = values[sc];
            }
            if (!append(output, &used, " ", 1)) {
                return false;
            }
            if (r == target && c == target_col) {
                caret = used + (value.first == value.last);
            }
            if (!append(output, &used, value.first,
                        (size_t)(value.last - value.first)) ||
                !append(output, &used, " |", 2)) {
                return false;
            }
        }
    }
    output[used] = '\0';
    const char *source = aether_markdown_document_text(document);
    int32_t first = (int32_t)scalar_position(source, table->lines[0].first);
    int32_t last = (int32_t)scalar_position(source,
        table->lines[table->row_count - 1].last);
    if (!aether_markdown_document_replace(document, first, last, output)) {
        return false;
    }
    *next_cursor = first + (int32_t)scalar_position(output, output + caret);
    AetherMarkdownRevision *revision = &document->history[document->index];
    revision->cursor = revision->anchor = *next_cursor;
    return true;
}

bool aether_markdown_document_table_cell(
    const AetherMarkdownDocument *document, int32_t cursor,
    AetherMarkdownTableCell *cell)
{
    const char *text = document ? aether_markdown_document_text(document) : NULL;
    Table table;
    Cell values[AETHER_MARKDOWN_TABLE_COLUMNS];
    if (!text || !cell || !locate(text, cursor, &table) ||
        split_cells(table.lines[table.active_row], values) != table.columns) {
        return false;
    }
    Cell value = values[table.active_column];
    *cell = (AetherMarkdownTableCell){
        (int32_t)scalar_position(text, value.first),
        (int32_t)scalar_position(text, value.last),
        (int32_t)table.active_row, (int32_t)table.active_column,
        (int32_t)table.columns};
    return true;
}

bool aether_markdown_document_table_cell_at(
    const AetherMarkdownDocument *document, int32_t table_cursor,
    uint32_t display_row, uint32_t column, AetherMarkdownTableCell *cell)
{
    const char *text = document ? aether_markdown_document_text(document) : NULL;
    Table table;
    Cell values[AETHER_MARKDOWN_TABLE_COLUMNS];
    if (!text || !cell || display_row >= AETHER_MARKDOWN_TABLE_ROWS ||
        !locate(text, table_cursor, &table)) {
        return false;
    }
    size_t physical = physical_row(display_row);
    if (physical >= table.row_count || column >= table.columns ||
        split_cells(table.lines[physical], values) != table.columns) {
        return false;
    }
    Cell value = values[column];
    *cell = (AetherMarkdownTableCell){
        (int32_t)scalar_position(text, value.first),
        (int32_t)scalar_position(text, value.last),
        (int32_t)physical, (int32_t)column, (int32_t)table.columns};
    return true;
}

static bool valid_cell_value(const char *value, char next)
{
    bool escaped = false;
    for (; *value; ++value) {
        if (*value == '\r' || *value == '\n' || (*value == '|' && !escaped)) {
            return false;
        }
        escaped = *value == '\\' && !escaped;
    }
    /* A terminal backslash cannot be allowed to escape the next delimiter. */
    return !escaped || next != '|';
}

bool aether_markdown_document_table_set_cell(
    AetherMarkdownDocument *document, int32_t cursor, const char *value,
    int32_t *next_cursor)
{
    AetherMarkdownTableCell cell;
    if (!value || !next_cursor ||
        !aether_markdown_document_table_cell(document, cursor, &cell) ||
        cell.row == 1) {
        return false;
    }
    const char *text = aether_markdown_document_text(document);
    size_t last = aether_markdown_document_offset(text, cell.last);
    if (!valid_cell_value(value, text[last])) {
        return false;
    }
    int32_t next = cell.first + aether_markdown_document_length(value);
    if (!aether_markdown_document_replace(document, cell.first, cell.last,
                                          value)) {
        return false;
    }
    AetherMarkdownRevision *revision = &document->history[document->index];
    revision->cursor = revision->anchor = next;
    *next_cursor = next;
    return true;
}

bool aether_markdown_document_table_apply(
    AetherMarkdownDocument *document, int32_t cursor,
    AetherMarkdownTableAction action, int32_t *next_cursor)
{
    const char *text = document ? aether_markdown_document_text(document) : NULL;
    Table table;
    if (!text || !next_cursor || !locate(text, cursor, &table)) {
        return false;
    }
    Change change = {.row_at = table.active_row > 0 ? table.active_row - 1 : 0,
                     .column_at = table.active_column,
                     .swap_column = SIZE_MAX};
    switch (action) {
        case AETHER_TABLE_ROW_ABOVE:
        case AETHER_TABLE_ROW_BELOW:
            if (table.active_row == 1 ||
                table.row_count == AETHER_MARKDOWN_TABLE_ROWS + 1) {
                return false;
            }
            change.row_at = table.active_row == 0 ?
                (size_t)(action == AETHER_TABLE_ROW_BELOW) :
                table.active_row - 1 + (size_t)(action == AETHER_TABLE_ROW_BELOW);
            change.row_delta = 1;
            break;
        case AETHER_TABLE_DELETE_ROW:
            if (table.active_row == 1 || table.row_count <= 2) {
                return false;
            }
            change.row_at = table.active_row > 1 ? table.active_row - 1 : 0;
            change.row_delta = -1;
            break;
        case AETHER_TABLE_COLUMN_BEFORE:
        case AETHER_TABLE_COLUMN_AFTER:
            if (table.columns == AETHER_MARKDOWN_TABLE_COLUMNS) {
                return false;
            }
            change.column_at += (size_t)(action == AETHER_TABLE_COLUMN_AFTER);
            change.column_delta = 1;
            break;
        case AETHER_TABLE_DELETE_COLUMN:
            if (table.columns <= 1) {
                return false;
            }
            change.column_delta = -1;
            break;
        case AETHER_TABLE_COLUMN_LEFT:
        case AETHER_TABLE_COLUMN_RIGHT:
            if ((action == AETHER_TABLE_COLUMN_LEFT && !table.active_column) ||
                (action == AETHER_TABLE_COLUMN_RIGHT &&
                 table.active_column + 1 == table.columns)) {
                return false;
            }
            change.swap_column = action == AETHER_TABLE_COLUMN_LEFT ?
                table.active_column - 1 : table.active_column + 1;
            change.column_at = table.active_column;
            break;
        case AETHER_TABLE_ALIGN_LEFT:
        case AETHER_TABLE_ALIGN_CENTER:
        case AETHER_TABLE_ALIGN_RIGHT: {
            const char *const marks[] = {":---", ":---:", "---:"};
            Cell rule[AETHER_MARKDOWN_TABLE_COLUMNS];
            (void)split_cells(table.lines[1], rule);
            Cell cell = rule[table.active_column];
            int32_t first = (int32_t)scalar_position(text, cell.first);
            int32_t last = (int32_t)scalar_position(text, cell.last);
            const char *mark = marks[action - AETHER_TABLE_ALIGN_LEFT];
            int32_t next = cursor > last ? cursor + (int32_t)strlen(mark) -
                (last - first) : cursor;
            if (!aether_markdown_document_replace(document, first, last, mark)) {
                return false;
            }
            AetherMarkdownRevision *revision = &document->history[document->index];
            revision->cursor = revision->anchor = next;
            *next_cursor = next;
            return true;
        }
        case AETHER_TABLE_TRANSPOSE:
            if (table.row_count - 1 > AETHER_MARKDOWN_TABLE_COLUMNS ||
                (table.row_count == 2 && table.columns == 1)) {
                return false;
            }
            change.transpose = true;
            break;
        case AETHER_TABLE_DELETE: {
            Cell range = {table.lines[0].first,
                          table.lines[table.row_count - 1].last};
            int32_t first = (int32_t)scalar_position(text, range.first);
            int32_t last = (int32_t)scalar_position(text, range.last);
            if (!aether_markdown_document_replace(document, first, last, "")) {
                return false;
            }
            *next_cursor = first;
            return true;
        }
        default:
            return false;
    }
    return rewrite(document, &table, change, next_cursor);
}
