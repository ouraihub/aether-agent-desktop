#include "verse_application.h"

#include <string.h>
#include <wchar.h>

static bool set_title(VerseApplicationDocument *document)
{
    const wchar_t *leaf = wcsrchr(document->markdown.path, L'\\');
    if (!leaf) {
        return false;
    }
    ++leaf;
    size_t length = wcslen(leaf);
    if (length >= AETHER_MARKDOWN_PATH) {
        return false;
    }
    memcpy(document->title, leaf, (length + 1U) * sizeof(*leaf));
    return true;
}

bool verse_application_init(VerseApplication *application)
{
    if (!application) {
        return false;
    }
    memset(application, 0, sizeof(*application));
    return true;
}

VerseApplicationDocument *verse_application_create_document(
    VerseApplication *application, const char *text, bool template_document)
{
    if (!application || !text || application->count >= VERSE_APPLICATION_DOCUMENTS) {
        return NULL;
    }
    VerseApplicationDocument *document =
        &application->documents[application->count++];
    if (!aether_markdown_document_start(
            &document->markdown, text, template_document)) {
        --application->count;
        return NULL;
    }
    application->active = application->count - 1;
    document->title[0] = 0;
    return document;
}

bool verse_application_start(VerseApplication *application)
{
    VerseApplicationDocument *document;
    if (!verse_application_init(application)) {
        return false;
    }
    document = verse_application_create_document(
        application, "# Verse\n\nMarkdown 文档示例。\n", false);
    if (!document) {
        return false;
    }
    memcpy(document->title, L"新建文档", sizeof(L"新建文档"));
    return true;
}

void verse_application_clear(VerseApplication *application)
{
    if (!application) {
        return;
    }
    for (int i = 0; i < application->count; ++i) {
        aether_markdown_document_clear(
            &application->documents[i].markdown);
    }
    memset(application, 0, sizeof(*application));
}

bool verse_application_activate(VerseApplication *application, int index)
{
    if (!application || index < 0 || index >= application->count) {
        return false;
    }
    application->active = index;
    return true;
}

void verse_application_close(VerseApplication *application, int index)
{
    if (!application || index < 0 || index >= application->count) {
        return;
    }
    aether_markdown_document_clear(&application->documents[index].markdown);
    for (int i = index; i + 1 < application->count; ++i) {
        application->documents[i] = application->documents[i + 1];
    }
    memset(&application->documents[application->count - 1], 0,
           sizeof(application->documents[0]));
    --application->count;
    if (!application->count) {
        application->active = 0;
    } else if (application->active >= application->count) {
        application->active = application->count - 1;
    } else if (application->active > index) {
        --application->active;
    }
}

VerseApplicationDocument *verse_application_active(
    VerseApplication *application)
{
    if (!application || application->active < 0 ||
        application->active >= application->count) {
        return NULL;
    }
    return &application->documents[application->active];
}

static bool open_document_result(
    VerseApplicationDocument *document,
    const AetherMarkdownStorageRequest *request)
{
    if (request->result != AETHER_MARKDOWN_DONE ||
        request->operation != AETHER_MARKDOWN_LOAD) {
        return false;
    }
    AetherMarkdownStorageResult result =
        aether_markdown_document_finish_storage(&document->markdown, request);
    if (result != AETHER_MARKDOWN_DONE) {
        return false;
    }
    if (!set_title(document)) {
        aether_markdown_document_clear(&document->markdown);
        return false;
    }
    return true;
}

bool verse_application_open_result(
    VerseApplication *application,
    const AetherMarkdownStorageRequest *request)
{
    if (!application || !request ||
        request->operation != AETHER_MARKDOWN_LOAD ||
        request->result != AETHER_MARKDOWN_DONE ||
        application->count >= VERSE_APPLICATION_DOCUMENTS) {
        return false;
    }
    VerseApplicationDocument *document =
        &application->documents[application->count];
    if (!open_document_result(document, request)) {
        return false;
    }
    application->active = application->count++;
    return true;
}

bool verse_application_replace_open_result(
    VerseApplication *application, int index,
    const AetherMarkdownStorageRequest *request)
{
    if (!application || !request || index < 0 || index >= application->count ||
        request->operation != AETHER_MARKDOWN_LOAD ||
        request->result != AETHER_MARKDOWN_DONE) {
        return false;
    }
    VerseApplicationDocument staged = {0};
    if (!open_document_result(&staged, request)) {
        return false;
    }
    aether_markdown_document_clear(&application->documents[index].markdown);
    application->documents[index] = staged;
    application->active = index;
    return true;
}


bool verse_application_edit(
    VerseApplication *application, const char *text, int32_t cursor)
{
    VerseApplicationDocument *document =
        verse_application_active(application);
    return document && aether_markdown_document_edit(
        &document->markdown, text, cursor);
}

bool verse_application_replace(
    VerseApplication *application, int32_t first, int32_t last,
    const char *value, int32_t cursor)
{
    VerseApplicationDocument *document =
        verse_application_active(application);
    return document && aether_markdown_document_replace(
        &document->markdown, first, last, value) &&
        (document->markdown.history[document->markdown.index].cursor = cursor,
         true);
}

bool verse_application_toggle_crlf(VerseApplication *application)
{
    VerseApplicationDocument *document =
        verse_application_active(application);
    if (!document) {
        return false;
    }
    document->markdown.crlf = !document->markdown.crlf;
    return true;
}

bool verse_application_history(VerseApplication *application, int direction)
{
    VerseApplicationDocument *document =
        verse_application_active(application);
    return document && aether_markdown_document_step(
        &document->markdown, direction);
}

bool verse_application_find(
    const VerseApplication *application, const char *query,
    int32_t from, bool forward, int32_t *start, int32_t *end)
{
    if (!application || application->active < 0 ||
        application->active >= application->count) {
        return false;
    }
    return aether_markdown_document_find(
        &application->documents[application->active].markdown,
        query, from, forward, start, end);
}

bool verse_application_table_cell(
    const VerseApplication *application, int32_t cursor,
    AetherMarkdownTableCell *cell)
{
    if (!application || application->active < 0 ||
        application->active >= application->count) {
        return false;
    }
    return aether_markdown_document_table_cell(
        &application->documents[application->active].markdown, cursor, cell);
}

bool verse_application_table_cell_at(
    const VerseApplication *application, int32_t table_cursor,
    uint32_t display_row, uint32_t column, AetherMarkdownTableCell *cell)
{
    if (!application || application->active < 0 ||
        application->active >= application->count) {
        return false;
    }
    return aether_markdown_document_table_cell_at(
        &application->documents[application->active].markdown,
        table_cursor, display_row, column, cell);
}

bool verse_application_table_set_cell(
    VerseApplication *application, int32_t cursor, const char *value,
    int32_t *next_cursor)
{
    VerseApplicationDocument *document = verse_application_active(application);
    return document && aether_markdown_document_table_set_cell(
        &document->markdown, cursor, value, next_cursor);
}

bool verse_application_insert_table(
    VerseApplication *application, int32_t first, int32_t last,
    unsigned rows, unsigned columns, int32_t *next_cursor)
{
    VerseApplicationDocument *document = verse_application_active(application);
    return document && aether_markdown_document_insert_table(
        &document->markdown, first, last, rows, columns, next_cursor);
}

bool verse_application_table_apply(
    VerseApplication *application, int32_t cursor,
    AetherMarkdownTableAction action, int32_t *next_cursor)
{
    VerseApplicationDocument *document = verse_application_active(application);
    return document && aether_markdown_document_table_apply(
        &document->markdown, cursor, action, next_cursor);
}

bool verse_application_prepare_save(
    const VerseApplication *application, const wchar_t *path,
    AetherMarkdownStorageRequest *request)
{
    if (!application || !path || !path[0] || !request ||
        wcslen(path) >= AETHER_MARKDOWN_PATH ||
        application->active < 0 || application->active >= application->count) {
        return false;
    }
    memcpy(request->path, path, (wcslen(path) + 1) * sizeof(*path));
    return aether_markdown_document_prepare_save(
        &application->documents[application->active].markdown, request);
}


bool verse_application_finish_save(
    VerseApplication *application,
    const AetherMarkdownStorageRequest *request)
{
    VerseApplicationDocument *document =
        verse_application_active(application);
    return document && request &&
        aether_markdown_document_finish_storage(
            &document->markdown, request) == AETHER_MARKDOWN_DONE;
}

bool verse_application_copy_text(
    const VerseApplication *application, char *output, size_t capacity)
{
    VerseApplicationDocument *document;
    size_t length;
    if (!application || !output || !capacity || application->active < 0 ||
        application->active >= application->count) {
        return false;
    }
    document = (VerseApplicationDocument *)&application->documents[
        application->active];
    length = strlen(aether_markdown_document_text(&document->markdown));
    if (length >= capacity) {
        return false;
    }
    memcpy(output, aether_markdown_document_text(&document->markdown), length + 1);
    return true;
}

int32_t verse_application_revision_count(
    const VerseApplication *application)
{
    if (!application || application->active < 0 ||
        application->active >= application->count) {
        return 0;
    }
    return application->documents[application->active].markdown.last + 1;
}

const char *verse_application_revision_text(
    const VerseApplication *application, int32_t index)
{
    if (!application || application->active < 0 ||
        application->active >= application->count || index < 0 ||
        index > application->documents[application->active].markdown.last) {
        return NULL;
    }
    return application->documents[application->active].markdown.history[index].text;
}
