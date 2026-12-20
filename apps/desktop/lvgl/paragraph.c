#include "shell.h"

#include <stdio.h>
#include <string.h>

static bool is_space(char value)
{
    return value == ' ' || value == '\t';
}

static int32_t scalar_prefix(const char *text, size_t bytes)
{
    int32_t count = 0;
    for (size_t i = 0; i < bytes; ++i) {
        if ((text[i] & 0xc0) != 0x80) {
            ++count;
        }
    }
    return count;
}

static int heading_level(const char *line)
{
    int level = 0;
    while (level < 6 && line[level] == '#') {
        ++level;
    }
    return level && is_space(line[level]) ? level : 0;
}

static size_t block_prefix(const char *line)
{
    size_t count = 0;
    int heading = heading_level(line);
    if (heading) {
        return (size_t)heading + 1;
    }
    if (*line && strchr(">-+*", *line)) {
        return is_space(line[1]) ? 2 : 0;
    }
    while (line[count] >= '0' && line[count] <= '9') {
        ++count;
    }
    if (count && line[count] == '.' && is_space(line[count + 1])) {
        return count + 2;
    }
    return 0;
}

static bool current_line(const VerseApp *app, size_t *start, size_t *end,
                         int32_t *first, int32_t *cursor)
{
    AetherMarkdownDocument *note = app->tab->note;
    const char *text = aether_markdown_document_text(note);
    int32_t position = note->history[note->index].cursor;
    size_t byte = aether_markdown_document_offset(text, position);
    *start = byte;
    *end = byte;
    while (*start && text[*start - 1] != '\n') {
        --*start;
    }
    while (text[*end] && text[*end] != '\n') {
        ++*end;
    }
    *first = scalar_prefix(text, *start);
    *cursor = position;
    return *end >= *start;
}

static bool apply_range(VerseApp *app, int32_t first, int32_t last,
                        const char *value, int32_t cursor)
{
    if (!verse_application_replace(&app->application, first, last, value,
                                   cursor)) {
        if (app->status) {
            lv_label_set_text(app->status, "无法修改段落，请检查文本长度");
        }
        return false;
    }
    app->tab->selected_from = (uint32_t)cursor;
    app->tab->selected_to = (uint32_t)cursor;
    app->refresh = true;
    return true;
}

static bool replace_line(VerseApp *app, const char *replacement,
                         int32_t cursor_offset)
{
    size_t start, end;
    int32_t first, cursor;
    if (!current_line(app, &start, &end, &first, &cursor)) {
        return false;
    }
    const char *text = aether_markdown_document_text(app->tab->note);
    int32_t last = scalar_prefix(text, end);
    size_t length = strlen(replacement);
    int32_t next = first + (int32_t)(cursor_offset > (int32_t)length
        ? length : cursor_offset);
    return apply_range(app, first, last, replacement, next);
}

static bool insert_at_cursor_line(VerseApp *app, bool above)
{
    size_t start, end;
    int32_t first, cursor;
    if (!current_line(app, &start, &end, &first, &cursor)) {
        return false;
    }
    const char *text = aether_markdown_document_text(app->tab->note);
    size_t position = above ? start : end;
    int32_t scalar = scalar_prefix(text, position);
    return apply_range(app, scalar, scalar, "\n", scalar + (above ? 1 : 0));
}

static bool toggle_task(VerseApp *app, const char *line)
{
    if (!strncmp(line, "- [ ] ", 6)) {
        return replace_line(app, "- [x] ", 6);
    }
    if (!strncmp(line, "- [x] ", 6) || !strncmp(line, "- [X] ", 6)) {
        return replace_line(app, "- [ ] ", 6);
    }
    char value[AETHER_MARKDOWN_BYTES];
    if (strlen(line) + 7 >= sizeof(value)) {
        return false;
    }
    (void)snprintf(value, sizeof(value), "- [ ] %s", line);
    return replace_line(app, value, 6);
}

static bool change_heading_level(VerseApp *app, int delta)
{
    size_t start, end;
    int32_t first, cursor;
    if (!current_line(app, &start, &end, &first, &cursor)) {
        return false;
    }
    const char *text = aether_markdown_document_text(app->tab->note);
    const char *line = text + start;
    int level = heading_level(line);
    if (!level) {
        return false;
    }
    int next = level + delta;
    if (next < 1 || next > 6) {
        return false;
    }
    char value[AETHER_MARKDOWN_BYTES];
    size_t content = end - start - (size_t)level;
    if (content + (size_t)next + 1 >= sizeof(value)) {
        return false;
    }
    memset(value, '#', (size_t)next);
    value[next] = ' ';
    memcpy(value + next + 1, line + level + 1, content - 1);
    value[next + content] = 0;
    return replace_line(app, value, cursor - first + delta);
}

static bool add_block(VerseApp *app, const char *open, const char *close)
{
    size_t start, end;
    int32_t first, cursor;
    if (!current_line(app, &start, &end, &first, &cursor)) {
        return false;
    }
    const char *text = aether_markdown_document_text(app->tab->note);
    size_t line_size = end - start;
    size_t open_size = strlen(open);
    size_t close_size = strlen(close);
    char value[AETHER_MARKDOWN_BYTES];
    if (open_size + line_size + close_size + 3 >= sizeof(value)) {
        return false;
    }
    memcpy(value, open, open_size);
    value[open_size] = '\n';
    memcpy(value + open_size + 1, text + start, line_size);
    value[open_size + 1 + line_size] = '\n';
    memcpy(value + open_size + line_size + 2, close, close_size);
    value[open_size + line_size + close_size + 2] = 0;
    return replace_line(app, value, (int32_t)(open_size + 1 + line_size));
}

static bool paragraph_marker(Command action)
{
    return action == PARAGRAPH ||
           (action >= HEADING_1 && action <= HEADING_6) ||
           action == QUOTE || action == BULLET || action == NUMBERED ||
           action == TASK_LIST;
}

void change_paragraph(VerseApp *app, Command action)
{
    static const char *const markers[] = {
        "", "# ", "## ", "### ", "#### ", "##### ", "###### ",
        "> ", "- ", "1. ", "- [ ] "
    };
    size_t start, end;
    int32_t first, cursor;
    if (!app->tab || !current_line(app, &start, &end, &first, &cursor)) {
        return;
    }
    const char *text = aether_markdown_document_text(app->tab->note);
    const char *line = text + start;
    int32_t relative = cursor - first;
    int marker_index = -1;
    if (paragraph_marker(action)) {
        marker_index = action == PARAGRAPH ? 0 :
            action == HEADING_1 ? 1 : action == HEADING_2 ? 2 :
            action == HEADING_3 ? 3 : action == HEADING_4 ? 4 :
            action == HEADING_5 ? 5 : action == HEADING_6 ? 6 :
            action == QUOTE ? 7 : action == BULLET ? 8 :
            action == NUMBERED ? 9 : 10;
    }
    if (marker_index >= 0) {
        size_t old = block_prefix(line);
        size_t marker_size = strlen(markers[marker_index]);
        if (old == marker_size && !memcmp(line, markers[marker_index], old)) {
            return;
        }
        char value[AETHER_MARKDOWN_BYTES];
        size_t line_size = end - start;
        if (line_size < old || line_size - old + marker_size >= sizeof(value)) {
            return;
        }
        memcpy(value, markers[marker_index], marker_size);
        memcpy(value + marker_size, line + old, line_size - old);
        value[marker_size + line_size - old] = 0;
        replace_line(app, value, relative + (int32_t)marker_size - (int32_t)old);
        return;
    }
    switch (action) {
        case PROMOTE_HEADING: change_heading_level(app, -1); break;
        case DEMOTE_HEADING: change_heading_level(app, 1); break;
        case CODE_BLOCK: add_block(app, "```", "```"); break;
        case FORMULA_BLOCK: add_block(app, "$$", "$$"); break;
        case MERMAID_BLOCK: add_block(app, "```mermaid", "```"); break;
        case HORIZONTAL_RULE: replace_line(app, "---", 0); break;
        case INSERT_ABOVE: insert_at_cursor_line(app, true); break;
        case INSERT_BELOW: insert_at_cursor_line(app, false); break;
        case INDENT: {
            char value[AETHER_MARKDOWN_BYTES];
            size_t line_size = end - start;
            if (line_size + 4 < sizeof(value)) {
                memcpy(value, "    ", 4);
                memcpy(value + 4, line, line_size);
                value[line_size + 4] = 0;
                replace_line(app, value, relative + 4);
            }
            break;
        }
        case OUTDENT: {
            size_t spaces = 0;
            while (spaces < 4 && (line[spaces] == ' ' || line[spaces] == '\t')) {
                ++spaces;
            }
            if (spaces) {
                replace_line(app, line + spaces, relative > (int32_t)spaces
                    ? relative - (int32_t)spaces : 0);
            }
            break;
        }
        case TOGGLE_TASK: toggle_task(app, line); break;
        default: break;
    }
}
