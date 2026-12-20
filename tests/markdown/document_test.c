#include "aether/markdown/document.h"
#include "aether/markdown/storage.h"

#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int edit_and_history(void)
{
    AetherMarkdownDocument document = {0};
    CHECK(aether_markdown_document_start(
        &document, "甲乙\r\n\r\n中间\r\n丙丁", false));
    CHECK(!aether_markdown_document_dirty(&document));
    CHECK(aether_markdown_document_offset(
        aether_markdown_document_text(&document), 2) == 6);
    CHECK(aether_markdown_document_replace(&document, 1, 8, "替换"));
    CHECK(strcmp(aether_markdown_document_text(&document), "甲替换丁") == 0);
    CHECK(aether_markdown_document_dirty(&document));
    CHECK(aether_markdown_document_step(&document, -1));
    CHECK(strcmp(aether_markdown_document_text(&document), "甲乙\n\n中间\n丙丁") == 0);
    CHECK(!aether_markdown_document_dirty(&document));
    CHECK(aether_markdown_document_step(&document, 1));
    CHECK(strcmp(aether_markdown_document_text(&document), "甲替换丁") == 0);
    CHECK(aether_markdown_document_step(&document, -1));
    CHECK(aether_markdown_document_edit(&document, "分支", 2));
    CHECK(!aether_markdown_document_step(&document, 1));
    aether_markdown_document_clear(&document);
    return 0;
}

static int save_snapshot(void)
{
    AetherMarkdownDocument document = {0};
    AetherMarkdownStorageRequest request = {0};
    CHECK(aether_markdown_document_start(&document, "# 标题\r\n正文", false));
    memcpy(request.path, L"C:\\fixture.md", sizeof(L"C:\\fixture.md"));
    CHECK(aether_markdown_document_edit(&document, "# 标题\n正文已改", 9));
    CHECK(aether_markdown_document_prepare_save(&document, &request));
    CHECK(request.operation == AETHER_MARKDOWN_SAVE);
    CHECK(!request.replace);
    CHECK(request.byte_count == sizeof("# 标题\r\n正文已改") - 1 &&
          !memcmp(request.bytes, "# 标题\r\n正文已改", request.byte_count));
    request.result = AETHER_MARKDOWN_DONE;
    CHECK(aether_markdown_document_finish_storage(&document, &request) ==
          AETHER_MARKDOWN_DONE);
    CHECK(!aether_markdown_document_dirty(&document));
    aether_markdown_document_clear(&document);
    return 0;
}

static int table_transactions(void)
{
    AetherMarkdownDocument note = {0};
    const char *source = "前言\n\n| 甲 | 乙 |\n| :--- | ---: |\n"
                         "| a\\|b | x |\n| c | y |\n\n尾声\n";
    int32_t cursor = 0;
    CHECK(aether_markdown_document_start(&note, source, false));
    CHECK(aether_markdown_document_table_apply(
        &note, 6, AETHER_TABLE_COLUMN_AFTER, &cursor));
    CHECK(strcmp(aether_markdown_document_text(&note),
        "前言\n\n| 甲 |  | 乙 |\n| :--- | --- | ---: |\n"
        "| a\\|b |  | x |\n| c |  | y |\n\n尾声\n") == 0);
    CHECK(aether_markdown_document_table_apply(
        &note, cursor, AETHER_TABLE_COLUMN_LEFT, &cursor));
    CHECK(aether_markdown_document_table_apply(
        &note, cursor, AETHER_TABLE_COLUMN_RIGHT, &cursor));
    CHECK(aether_markdown_document_table_apply(
        &note, cursor, AETHER_TABLE_DELETE_COLUMN, &cursor));
    CHECK(strcmp(aether_markdown_document_text(&note), source) == 0);
    CHECK(aether_markdown_document_table_apply(
        &note, 6, AETHER_TABLE_ALIGN_CENTER, &cursor));
    CHECK(strstr(aether_markdown_document_text(&note), "| :---: | ---: |"));
    CHECK(aether_markdown_document_table_apply(
        &note, cursor, AETHER_TABLE_ALIGN_RIGHT, &cursor));
    CHECK(strstr(aether_markdown_document_text(&note), "| ---: | ---: |"));
    CHECK(aether_markdown_document_table_apply(
        &note, cursor, AETHER_TABLE_ALIGN_LEFT, &cursor));
    CHECK(strcmp(aether_markdown_document_text(&note), source) == 0);
    CHECK(aether_markdown_document_table_apply(
        &note, 6, AETHER_TABLE_TRANSPOSE, &cursor));
    const char *transposed = "前言\n\n| 甲 | a\\|b | c |\n| --- | --- | --- |\n"
                             "| 乙 | x | y |\n\n尾声\n";
    CHECK(strcmp(aether_markdown_document_text(&note), transposed) == 0);
    CHECK(aether_markdown_document_table_apply(
        &note, cursor, AETHER_TABLE_DELETE, &cursor));
    CHECK(strcmp(aether_markdown_document_text(&note), "前言\n\n\n\n尾声\n") == 0);
    CHECK(aether_markdown_document_step(&note, -1));
    CHECK(strcmp(aether_markdown_document_text(&note), transposed) == 0);
    CHECK(aether_markdown_document_step(&note, -1));
    CHECK(strcmp(aether_markdown_document_text(&note), source) == 0);
    CHECK(!aether_markdown_document_table_apply(
        &note, 6, AETHER_TABLE_COLUMN_LEFT, &cursor));
    CHECK(!aether_markdown_document_table_apply(
        &note, 0, AETHER_TABLE_DELETE, &cursor));
    CHECK(strcmp(aether_markdown_document_text(&note), source) == 0);
    aether_markdown_document_clear(&note);

    CHECK(aether_markdown_document_start(&note, "| A |\n| --- |", false));
    CHECK(!aether_markdown_document_table_apply(
        &note, 2, AETHER_TABLE_DELETE_COLUMN, &cursor));
    CHECK(aether_markdown_document_table_apply(
        &note, 2, AETHER_TABLE_COLUMN_BEFORE, &cursor));
    CHECK(strcmp(aether_markdown_document_text(&note),
                 "|  | A |\n| --- | --- |") == 0);
    aether_markdown_document_clear(&note);
    return 0;
}

static int table_preview_hits(void)
{
    AetherMarkdownDocument note = {0};
    const char *source = "正文 | 不是表头\n"
        "  | 甲\\|乙 | B | C |\n"
        "  | :--- | :-: | ---: |\n"
        "  | --- | --- | --- |\n"
        "  | k\\\\|r\\|s|end|\n"
        "  | x | y |\n";
    CHECK(aether_markdown_document_start(&note, source, false));
    const char *text = aether_markdown_document_text(&note);
    const char *head = strchr(text, '\n') + 1;
    int32_t start = aether_markdown_document_length(text) -
                    aether_markdown_document_length(head);
    AetherMarkdownTableBlock block;
    const char invalid[] = "| A | B |\n| --- | ::: |";
    CHECK(!aether_markdown_table_block(invalid,
                                       invalid + sizeof(invalid) - 1, &block));
    CHECK(aether_markdown_table_block(head, text + strlen(text), &block));
    CHECK(block.rows == 3 && block.columns == 3);
    CHECK(block.alignment[0] == AETHER_MARKDOWN_TABLE_LEFT);
    CHECK(block.alignment[1] == AETHER_MARKDOWN_TABLE_CENTER);
    CHECK(block.alignment[2] == AETHER_MARKDOWN_TABLE_RIGHT);
    CHECK(strcmp(block.after, "  | x | y |\n") == 0);
    AetherMarkdownTableCell cell;
    CHECK(aether_markdown_document_table_cell_at(&note, start, 0, 0, &cell));
    CHECK(cell.first == start + 4 && cell.last == cell.first + 4);
    CHECK(aether_markdown_document_table_cell_at(&note, start, 2, 1, &cell));
    CHECK(cell.row == 3 && cell.column == 1);
    const char *first = text + aether_markdown_document_offset(text, cell.first);
    CHECK(strncmp(first, "r\\|s|end|", 9) == 0);
    CHECK(!aether_markdown_document_table_cell_at(&note, start, 3, 1, &cell));
    int32_t next = -1;
    CHECK(!aether_markdown_document_table_set_cell(
        &note, cell.first, "unescaped|pipe", &next));
    CHECK(!aether_markdown_document_table_set_cell(
        &note, cell.first, "slash\\", &next));
    CHECK(note.index == 0 && next == -1);
    CHECK(aether_markdown_document_table_set_cell(
        &note, cell.first, "edited\\|cell", &next));
    CHECK(strstr(aether_markdown_document_text(&note), "k\\\\|edited\\|cell|end|"));
    aether_markdown_document_clear(&note);
    return 0;
}

static int table_outside_fences(void)
{
    AetherMarkdownDocument note = {0};
    const char *source = "  ````markdown\n```\n| In code |\n| --- |\n  ````\n"
        "| Outside |\n| --- |\n\n~~~\n| Still code |\n| --- |\n";
    CHECK(aether_markdown_document_start(&note, source, false));
    int32_t next = -1;
    AetherMarkdownTableCell cell;
    const char *inside = strstr(source, "| In code |");
    int32_t caret = (int32_t)(inside - source) + 2;
    CHECK(!aether_markdown_document_table_cell(&note, caret, &cell));
    CHECK(!aether_markdown_document_table_apply(
        &note, caret, AETHER_TABLE_DELETE, &next));
    CHECK(!aether_markdown_document_table_apply(
        &note, aether_markdown_document_length(source) - 4,
        AETHER_TABLE_DELETE, &next));
    CHECK(next == -1 && note.index == 0);
    const char *outside = strstr(source, "| Outside |");
    caret = (int32_t)(outside - source) + 2;
    CHECK(aether_markdown_document_table_apply(
        &note, caret, AETHER_TABLE_ALIGN_RIGHT, &next));
    CHECK(strstr(aether_markdown_document_text(&note), "| Outside |\n| ---: |"));
    CHECK(strstr(aether_markdown_document_text(&note), "| In code |\n| --- |"));
    aether_markdown_document_clear(&note);
    return 0;
}

static int insert_table(void)
{
    AetherMarkdownDocument note = {0};
    const char *source = "正文\r\n下一段\r\n";
    int32_t next = -1;
    CHECK(aether_markdown_document_start(&note, source, false));
    CHECK(!aether_markdown_document_insert_table(&note, 0, 2, 0, 4, &next));
    CHECK(!aether_markdown_document_insert_table(&note, 0, 2, 2, 21, &next));
    CHECK(note.index == 0 && next == -1);
    CHECK(aether_markdown_document_insert_table(&note, 0, 3, 2, 4, &next));
    CHECK(strcmp(aether_markdown_document_text(&note),
        "正文\n\n|  |  |  |  |\n| --- | --- | --- | --- |\n"
        "|  |  |  |  |\n\n下一段\n") == 0);
    AetherMarkdownTableCell cell;
    CHECK(aether_markdown_document_table_cell(&note, next, &cell));
    CHECK(cell.row == 2 && cell.column == 0);
    CHECK(note.crlf && note.index == 1);
    CHECK(aether_markdown_document_step(&note, -1));
    CHECK(strcmp(aether_markdown_document_text(&note), "正文\n下一段\n") == 0);
    CHECK(aether_markdown_document_start(&note, "```\nx\n```", false));
    CHECK(!aether_markdown_document_insert_table(&note, 4, 4, 3, 3, &next));
    CHECK(note.index == 0);
    aether_markdown_document_clear(&note);
    return 0;
}

int main(void)
{
    int result = edit_and_history();
    if (result == 0) result = save_snapshot();
    if (result == 0) result = table_transactions();
    if (result == 0) result = table_preview_hits();
    if (result == 0) result = table_outside_fences();
    if (result == 0) result = insert_table();
    if (result != 0) {
        (void)fprintf(stderr, "Markdown document check failed at %d\n", result);
    }
    return result != 0;
}
