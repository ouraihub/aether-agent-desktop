#include "verse_application.h"

#include <stdio.h>
#include <string.h>

#define CHECK(value) do { \
    if (!(value)) { \
        (void)fprintf(stderr, "check failed at %d\n", __LINE__); \
        return 1; \
    } \
} while (0)

static int document_history(void)
{
    VerseApplication application = {0};
    CHECK(verse_application_start(&application));
    VerseApplicationDocument *document =
        verse_application_active(&application);
    CHECK(document != NULL);
    CHECK(strcmp(aether_markdown_document_text(&document->markdown),
                 "# Verse\n\nMarkdown 文档示例。\n") == 0);
    CHECK(verse_application_edit(&application, "Edited\n", 7));
    CHECK(verse_application_history(&application, -1));
    CHECK(strcmp(aether_markdown_document_text(&document->markdown),
                 "# Verse\n\nMarkdown 文档示例。\n") == 0);
    CHECK(verse_application_history(&application, 1));
    CHECK(strcmp(aether_markdown_document_text(&document->markdown),
                 "Edited\n") == 0);
    verse_application_clear(&application);
    return 0;
}

static int edit_operations(void)
{
    VerseApplication application = {0};
    CHECK(verse_application_start(&application));
    CHECK(verse_application_edit(&application, "one\ntwo\nthree\n", 0));
    CHECK(verse_application_replace(&application, 4, 7, "TWO", 7));
    CHECK(strcmp(aether_markdown_document_text(
        &verse_application_active(&application)->markdown),
        "one\nTWO\nthree\n") == 0);
    CHECK(verse_application_toggle_crlf(&application));
    CHECK(verse_application_active(&application)->markdown.crlf);
    verse_application_clear(&application);
    return 0;
}

static int markdown_queries(void)
{
    VerseApplication application = {0};
    int32_t first = 0;
    int32_t last = 0;
    int32_t next = 0;
    CHECK(verse_application_start(&application));
    CHECK(verse_application_edit(&application,
        "alpha\nalpha\n| A | B |\n|---|---|\n| x | y |\n", 0));
    CHECK(verse_application_find(&application, "alpha", 0, true,
                                 &first, &last));
    CHECK(first == 0 && last == 5);
    CHECK(verse_application_find(&application, "alpha", last, true,
                                 &first, &last));
    CHECK(first == 6 && last == 11);
    CHECK(verse_application_find(&application, "alpha", first, false,
                                 &first, &last));
    CHECK(first == 0 && last == 5);
    AetherMarkdownTableCell cell;
    CHECK(verse_application_table_cell_at(&application, 12, 1, 0, &cell));
    CHECK(verse_application_table_set_cell(
        &application, cell.first, "changed", &next));
    CHECK(strcmp(aether_markdown_document_text(
        &verse_application_active(&application)->markdown),
        "alpha\nalpha\n| A | B |\n|---|---|\n| changed | y |\n") == 0);
    int32_t caret = 0;
    CHECK(verse_application_table_apply(&application, 15,
                                       AETHER_TABLE_ROW_BELOW, &caret));
    CHECK(strstr(aether_markdown_document_text(
        &verse_application_active(&application)->markdown), "|  |  |") != NULL);
    CHECK(verse_application_table_apply(&application, caret,
                                       AETHER_TABLE_DELETE_ROW, &caret));
    CHECK(verse_application_history(&application, -1));
    CHECK(aether_markdown_block_kind("```mermaid", 10) ==
          AETHER_MARKDOWN_BLOCK_MERMAID);
    CHECK(aether_markdown_block_kind("[note]: footnote", 17) ==
          AETHER_MARKDOWN_BLOCK_FOOTNOTE);
    CHECK(aether_markdown_block_kind("> [!TIP] text", 13) ==
          AETHER_MARKDOWN_BLOCK_CALLOUT);
    verse_application_clear(&application);
    return 0;
}

static int open_and_save(void)
{
    VerseApplication application = {0};
    AetherMarkdownStorageRequest request = {0};
    CHECK(verse_application_start(&application));
    request.operation = AETHER_MARKDOWN_LOAD;
    request.result = AETHER_MARKDOWN_DONE;
    memcpy(request.path, L"C:\\fixture.md", sizeof(L"C:\\fixture.md"));
    memcpy(request.bytes, "Original\n", sizeof("Original\n"));
    CHECK(verse_application_open_result(&application, &request));
    VerseApplicationDocument *document =
        verse_application_active(&application);
    CHECK(document != NULL);
    CHECK(strcmp(aether_markdown_document_text(&document->markdown),
                 "Original\n") == 0);
    CHECK(verse_application_edit(&application, "Edited\n", 7));
    CHECK(verse_application_prepare_save(
        &application, L"C:\\fixture.md", &request));
    CHECK(request.operation == AETHER_MARKDOWN_SAVE);
    CHECK(request.replace);
    CHECK(strcmp(request.bytes, "Edited\n") == 0);
    request.result = AETHER_MARKDOWN_DONE;
    CHECK(verse_application_finish_save(&application, &request));
    CHECK(!aether_markdown_document_dirty(&document->markdown));
    verse_application_clear(&application);
    return 0;
}

int main(void)
{
    if (document_history() || edit_operations() || markdown_queries() ||
        open_and_save()) {
        return 1;
    }
    return 0;
}
