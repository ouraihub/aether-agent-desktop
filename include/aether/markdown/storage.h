#ifndef AETHER_MARKDOWN_STORAGE_H
#define AETHER_MARKDOWN_STORAGE_H

#include "aether/markdown/document.h"

typedef enum AetherMarkdownStorageOperation {
    AETHER_MARKDOWN_LOAD,
    AETHER_MARKDOWN_SAVE,
    AETHER_MARKDOWN_RENAME,
    AETHER_MARKDOWN_LIST
} AetherMarkdownStorageOperation;

typedef enum AetherMarkdownStorageResult {
    AETHER_MARKDOWN_DONE,
    AETHER_MARKDOWN_CONFLICT,
    AETHER_MARKDOWN_IO_ERROR,
    AETHER_MARKDOWN_INVALID_TEXT,
    AETHER_MARKDOWN_LIMIT
} AetherMarkdownStorageResult;

typedef struct AetherMarkdownStorageRequest {
    AetherMarkdownStorageOperation operation;
    wchar_t path[AETHER_MARKDOWN_PATH];
    wchar_t destination[AETHER_MARKDOWN_PATH];
    char bytes[AETHER_MARKDOWN_BYTES];
    char expected[AETHER_MARKDOWN_BYTES];
    wchar_t files[AETHER_MARKDOWN_FILES][AETHER_MARKDOWN_PATH];
    int count;
    bool replace;
    AetherMarkdownStorageResult result;
} AetherMarkdownStorageRequest;

bool aether_markdown_document_prepare_save(
    const AetherMarkdownDocument *document,
    AetherMarkdownStorageRequest *request);
AetherMarkdownStorageResult aether_markdown_document_finish_storage(
    AetherMarkdownDocument *document,
    const AetherMarkdownStorageRequest *request);

/* Executes one caller-owned request for one selected path; never retains it. */
AetherMarkdownStorageResult aether_markdown_storage_execute(
    AetherMarkdownStorageRequest *request);

#endif
