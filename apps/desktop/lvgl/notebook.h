#ifndef VERSE_NOTEBOOK_H
#define VERSE_NOTEBOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NOTE_BYTES 16384
#define NOTE_PATH 260
#define NOTE_HISTORY 32
#define NOTE_FILES 64

typedef struct Revision {
    char *text;
    int32_t cursor;
    int32_t anchor;
} Revision;

/* Zero-initialized. Single owner. Text snapshots are UTF-8, LF, NUL-terminated.
 * The currently bound disk image is kept separately for conflict detection. */
typedef struct Note {
    wchar_t path[NOTE_PATH];
    char baseline[NOTE_BYTES];
    Revision history[NOTE_HISTORY];
    int index, last;
    bool crlf, bom;
    uint64_t change;
    bool recovered;
} Note;

typedef enum NoteOperation { LOAD, SAVE, LIST } NoteOperation;
typedef enum NoteResult { DONE, CONFLICT, IO_ERROR, INVALID_TEXT, LIMIT } NoteResult;

typedef struct NoteRequest {
    NoteOperation operation;
    wchar_t path[NOTE_PATH];
    char bytes[NOTE_BYTES];
    char expected[NOTE_BYTES];
    bool replace;
    int count;
    wchar_t files[NOTE_FILES][NOTE_PATH];
    NoteResult result;
} NoteRequest;

/* All inputs borrowed for the call. Changes are atomic on allocation error. */
void note_clear(Note *note);
bool note_start(Note *note, const char *source, bool template_note);
const char *note_text(const Note *note);
bool note_edit(Note *note, const char *text, int32_t cursor);
/* Half-open Unicode scalar indices, normalized LF. On failure no mutation. */
bool note_replace(Note *note, int32_t first, int32_t last, const char *value);
bool note_step(Note *note, int direction);
bool note_dirty(const Note *note);
size_t note_offset(const char *text, int32_t position);
int32_t note_length(const char *text);
uint32_t note_word_count(const char *text);
bool note_prepare(const Note *note, NoteRequest *request);
NoteResult note_finish(Note *note, const NoteRequest *request);

/* Platform storage: exclusively owns request until completion, no UI state. */
void note_execute(NoteRequest *request);
#endif
