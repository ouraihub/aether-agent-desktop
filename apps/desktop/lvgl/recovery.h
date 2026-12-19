#ifndef VERSE_RECOVERY_H
#define VERSE_RECOVERY_H

#include "aether/markdown/document.h"

typedef struct RecoveryRecord {
    wchar_t path[AETHER_MARKDOWN_PATH];
    wchar_t key[AETHER_MARKDOWN_PATH];
    char text[AETHER_MARKDOWN_BYTES];
    int32_t cursor;
    uint64_t id;
} RecoveryRecord;

typedef enum RecoveryResult {
    RECOVERY_DONE,
    RECOVERY_NOT_FOUND,
    RECOVERY_IO_ERROR,
    RECOVERY_INVALID,
    RECOVERY_LIMIT
} RecoveryResult;

/* Serialize calls (including across instances sharing a draft). Inputs are
 * borrowed NUL-terminated strings. Use a local Markdown path (metadata only;
 * key ignored), or L"" and a stable nonempty untitled key under
 * AETHER_MARKDOWN_PATH.
 * Text is UTF-8 LF; cursor counts Unicode code points. Reads return a fully
 * owned snapshot on DONE only, never a binding or permission to save. */
RecoveryResult recovery_write(const wchar_t *path, const wchar_t *untitled_key,
                              const char *text, int32_t cursor);
RecoveryResult recovery_read(const wchar_t *path, const wchar_t *untitled_key,
                             RecoveryRecord *record);
RecoveryResult recovery_remove(const wchar_t *path, const wchar_t *untitled_key);

/* Enumerate valid untitled drafts by increasing id. Pass zero to start, then
 * the returned id. NOT_FOUND ends the scan; LIMIT bounds oversized stores. */
RecoveryResult recovery_next(uint64_t after_id, RecoveryRecord *record);

#endif
