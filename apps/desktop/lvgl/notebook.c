#include "notebook.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define BOM "\xef\xbb\xbf"

void note_clear(Note *note)
{
    for (int i = 0; i <= note->last; ++i) {
        free(note->history[i].text);
    }
    memset(note, 0, sizeof(*note));
}

const char *note_text(const Note *note)
{
    return note->history[note->index].text;
}

size_t note_offset(const char *text, int32_t position)
{
    size_t offset = 0;
    while (text[offset] && position-- > 0) {
        do {
            ++offset;
        } while ((text[offset] & 0xc0) == 0x80);
    }
    return offset;
}

int32_t note_length(const char *text)
{
    int32_t length = 0;
    while (*text) {
        length += (*text++ & 0xc0) != 0x80;
    }
    return length;
}

static bool word_scalar(uint32_t scalar)
{
    return (scalar >= 0x3400 && scalar <= 0x4dbf) ||
           (scalar >= 0x4e00 && scalar <= 0x9fff) ||
           (scalar >= 0xf900 && scalar <= 0xfaff) ||
           (scalar >= 0x3040 && scalar <= 0x30ff) ||
           (scalar >= 0xac00 && scalar <= 0xd7af);
}

uint32_t note_word_count(const char *text)
{
    uint32_t words = 0;
    bool latin_word = false;
    while (*text) {
        const unsigned char *bytes = (const unsigned char *)text;
        uint32_t scalar;
        size_t width;
        if (bytes[0] < 0x80) {
            scalar = bytes[0];
            width = 1;
        } else if ((bytes[0] & 0xe0) == 0xc0) {
            scalar = bytes[0] & 0x1f;
            width = 2;
        } else if ((bytes[0] & 0xf0) == 0xe0) {
            scalar = bytes[0] & 0x0f;
            width = 3;
        } else {
            scalar = bytes[0] & 0x07;
            width = 4;
        }
        for (size_t i = 1; i < width; ++i) {
            scalar = (scalar << 6) | (bytes[i] & 0x3f);
        }
        text += width;
        if (word_scalar(scalar)) {
            ++words;
            latin_word = false;
        } else if ((scalar >= 'a' && scalar <= 'z') ||
                   (scalar >= 'A' && scalar <= 'Z') ||
                   (scalar >= '0' && scalar <= '9') || scalar == '_') {
            if (!latin_word) {
                ++words;
            }
            latin_word = true;
        } else if (scalar >= 0x80 &&
                   !((scalar >= 0x2000 && scalar <= 0x206f) ||
                     (scalar >= 0x3000 && scalar <= 0x303f) ||
                     (scalar >= 0xfe00 && scalar <= 0xfe0f) ||
                     (scalar >= 0x1f3fb && scalar <= 0x1f3ff) ||
                     (scalar >= 0xe0100 && scalar <= 0xe01ef) ||
                     scalar == 0x200d)) {
            ++words;
            latin_word = false;
        } else {
            latin_word = false;
        }
    }
    return words;
}

bool note_start(Note *note, const char *source, bool template_note)
{
    size_t len = strlen(source);
    if (len >= NOTE_BYTES) {
        return false;
    }
    char *copy = malloc(len + 1);
    if (!copy) {
        return false;
    }
    note_clear(note);
    if (!template_note) {
        memcpy(note->baseline, source, len + 1);
    }
    note->bom = strncmp(source, BOM, 3) == 0;
    note->crlf = strstr(source, "\r\n") != NULL;
    char *out = copy;
    for (const char *p = source + (note->bom ? 3 : 0); *p; ++p) {
        if (*p != '\r' || p[1] != '\n') {
            *out++ = *p;
        }
    }
    *out = '\0';
    note->history[0].text = copy;
    return true;
}

bool note_edit(Note *note, const char *text, int32_t cursor)
{
    if (strchr(text, '\r')) {
        return false;
    }
    if (strcmp(note_text(note), text) == 0) {
        note->history[note->index].cursor = cursor;
        note->history[note->index].anchor = cursor;
        return true;
    }
    size_t size = strlen(text) + 1;
    if (size > NOTE_BYTES) {
        return false;
    }
    char *copy = malloc(size);
    if (!copy) {
        return false;
    }
    memcpy(copy, text, size);
    while (note->last > note->index) {
        free(note->history[note->last--].text);
    }
    if (note->index == NOTE_HISTORY - 1) {
        free(note->history[0].text);
        memmove(note->history, note->history + 1,
                sizeof(Revision) * (NOTE_HISTORY - 1));
        --note->index;
    }
    note->history[++note->index] = (Revision){copy, cursor, cursor};
    ++note->change;
    note->last = note->index;
    return true;
}

bool note_replace(Note *note, int32_t first, int32_t last, const char *value)
{
    const char *text = note_text(note);
    if (first < 0 || first > last || last > note_length(text)) {
        return false;
    }
    size_t start = note_offset(text, first);
    const char *tail = text + note_offset(text, last);
    size_t size = strlen(value);
    size_t rest = strlen(tail);
    char changed[NOTE_BYTES];
    if (size >= sizeof(changed) - start - rest) {
        return false;
    }
    memcpy(changed, text, start);
    memcpy(changed + start, value, size);
    memcpy(changed + start + size, tail, rest + 1);
    return note_edit(note, changed, first + note_length(value));
}

bool note_step(Note *note, int direction)
{
    int index = note->index + direction;
    if (index < 0 || index > note->last) {
        return false;
    }
    note->index = index;
    ++note->change;
    return true;
}

bool note_dirty(const Note *note)
{
    if (note->recovered) {
        return true;
    }
    const char *p = note->baseline + (note->bom ? 3 : 0);
    const char *text = note_text(note);
    while (*p) {
        if (*p == '\r' && p[1] == '\n') {
            ++p;
        }
        if (*text++ != *p++) {
            return true;
        }
    }
    return *text != 0;
}

bool note_prepare(const Note *note, NoteRequest *request)
{
    request->operation = SAVE;
    request->replace = note->path[0] && !wcscmp(note->path, request->path);
    if (request->replace) {
        memcpy(request->expected, note->baseline, strlen(note->baseline) + 1);
    }
    size_t count = 0;
    if (note->bom) {
        memcpy(request->bytes, BOM, 3);
        count = 3;
    }
    for (const char *p = note_text(note); *p; ++p) {
        bool cr = note->crlf && *p == '\n';
        if (count + (cr ? 2u : 1u) >= NOTE_BYTES) {
            return false;
        }
        if (cr) {
            request->bytes[count++] = '\r';
        }
        request->bytes[count++] = *p;
    }
    request->bytes[count] = 0;
    return true;
}

NoteResult note_finish(Note *note, const NoteRequest *request)
{
    if (request->result != DONE || request->operation == LIST) {
        return request->result;
    }
    if (request->operation == LOAD) {
        if (!note_start(note, request->bytes, false)) {
            return LIMIT;
        }
    } else {
        memcpy(note->baseline, request->bytes, strlen(request->bytes) + 1);
        note->recovered = false;
    }
    memcpy(note->path, request->path, sizeof(note->path));
    return DONE;
}
