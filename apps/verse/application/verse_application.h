#ifndef VERSE_APPLICATION_H
#define VERSE_APPLICATION_H

#include "aether/markdown/storage.h"

#include <stdbool.h>

#define VERSE_APPLICATION_DOCUMENTS 6

typedef struct VerseApplicationDocument {
    AetherMarkdownDocument markdown;
    wchar_t title[AETHER_MARKDOWN_PATH];
} VerseApplicationDocument;

typedef struct VerseApplication {
    VerseApplicationDocument documents[VERSE_APPLICATION_DOCUMENTS];
    int count;
    int active;
} VerseApplication;

bool verse_application_init(VerseApplication *application);
bool verse_application_start(VerseApplication *application);
VerseApplicationDocument *verse_application_create_document(
    VerseApplication *application, const char *text, bool template_document);
void verse_application_clear(VerseApplication *application);
VerseApplicationDocument *verse_application_active(
    VerseApplication *application);
bool verse_application_activate(
    VerseApplication *application, int index);
void verse_application_close(
    VerseApplication *application, int index);
bool verse_application_open_result(
    VerseApplication *application,
    const AetherMarkdownStorageRequest *request);
bool verse_application_replace_open_result(
    VerseApplication *application, int index,
    const AetherMarkdownStorageRequest *request);
bool verse_application_edit(
    VerseApplication *application, const char *text, int32_t cursor);
bool verse_application_replace(
    VerseApplication *application, int32_t first, int32_t last,
    const char *value, int32_t cursor);
bool verse_application_toggle_crlf(VerseApplication *application);
bool verse_application_history(VerseApplication *application, int direction);
bool verse_application_find(
    const VerseApplication *application, const char *query,
    int32_t from, bool forward, int32_t *start, int32_t *end);
bool verse_application_table_cell(
    const VerseApplication *application, int32_t cursor,
    AetherMarkdownTableCell *cell);
bool verse_application_table_cell_at(
    const VerseApplication *application, int32_t table_cursor,
    uint32_t display_row, uint32_t column, AetherMarkdownTableCell *cell);
bool verse_application_table_set_cell(
    VerseApplication *application, int32_t cursor, const char *value,
    int32_t *next_cursor);
bool verse_application_insert_table(
    VerseApplication *application, int32_t first, int32_t last,
    unsigned rows, unsigned columns, int32_t *next_cursor);
bool verse_application_table_apply(
    VerseApplication *application, int32_t cursor,
    AetherMarkdownTableAction action, int32_t *next_cursor);
bool verse_application_prepare_save(
    const VerseApplication *application, const wchar_t *path,
    AetherMarkdownStorageRequest *request);
bool verse_application_finish_save(
    VerseApplication *application,
    const AetherMarkdownStorageRequest *request);
bool verse_application_copy_text(
    const VerseApplication *application, char *output, size_t capacity);
int32_t verse_application_revision_count(
    const VerseApplication *application);
const char *verse_application_revision_text(
    const VerseApplication *application, int32_t index);

#endif
