#include "aether/markdown/storage.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define BOM "\xef\xbb\xbf"

const char *aether_markdown_encoding_name(AetherMarkdownEncoding encoding)
{
    static const char *const names[AETHER_MARKDOWN_ENCODING_COUNT] = {
        "UTF-8", "GBK", "GB18030", "Big5", "Shift_JIS", "EUC-JP",
        "EUC-KR", "Windows-1252", "ISO-8859-1", "UTF-16LE", "UTF-16BE"
    };
    return encoding < AETHER_MARKDOWN_ENCODING_COUNT ? names[encoding] : names[AETHER_MARKDOWN_ENCODING_UTF8];
}

void aether_markdown_document_clear(AetherMarkdownDocument *note)
{
    for (int i = 0; i <= note->last; ++i) {
        free(note->history[i].text);
    }
    memset(note, 0, sizeof(*note));
}

const char *aether_markdown_document_text(const AetherMarkdownDocument *note)
{
    return note->history[note->index].text;
}

size_t aether_markdown_document_offset(const char *text, int32_t position)
{
    size_t offset = 0;
    while (text[offset] && position-- > 0) {
        do {
            ++offset;
        } while ((text[offset] & 0xc0) == 0x80);
    }
    return offset;
}

int32_t aether_markdown_document_length(const char *text)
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

uint32_t aether_markdown_document_word_count(const char *text)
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

bool aether_markdown_document_start(
    AetherMarkdownDocument *note, const char *source, bool template_note)
{
    size_t len = strlen(source);
    if (len >= AETHER_MARKDOWN_BYTES) {
        return false;
    }
    char *copy = malloc(len + 1);
    if (!copy) {
        return false;
    }
    aether_markdown_document_clear(note);
    note->bom = strncmp(source, BOM, 3) == 0;
    note->crlf = strstr(source, "\r\n") != NULL;
    note->encoding = AETHER_MARKDOWN_ENCODING_UTF8;
    note->saved_encoding = AETHER_MARKDOWN_ENCODING_UTF8;
    note->saved_crlf = note->crlf;
    note->saved_bom = note->bom;
    char *out = copy;
    for (const char *p = source + (note->bom ? 3 : 0); *p; ++p) {
        if (*p != '\r' || p[1] != '\n') {
            *out++ = *p;
        }
    }
    *out = '\0';
    if (!template_note) {
        memcpy(note->baseline, copy, (size_t)(out - copy) + 1);
    }
    note->history[0].text = copy;
    return true;
}

bool aether_markdown_document_find(
    const AetherMarkdownDocument *note, const char *query,
    int32_t from, bool forward, int32_t *start, int32_t *end)
{
    const char *text = note ? aether_markdown_document_text(note) : NULL;
    size_t text_size = text ? strlen(text) : 0;
    size_t query_size = query ? strlen(query) : 0;
    size_t from_byte;
    size_t found = SIZE_MAX;
    if (!note || !query || !query_size || !text_size ||
        query_size > text_size || from < 0 || !start || !end) {
        return false;
    }
    from_byte = aether_markdown_document_offset(text, from);
    if (forward) {
        for (size_t i = from_byte; i + query_size <= text_size; ++i) {
            if (!memcmp(text + i, query, query_size)) {
                found = i;
                break;
            }
        }
    } else {
        size_t limit = from_byte > text_size ? text_size : from_byte;
        for (size_t i = 0; i + query_size <= limit; ++i) {
            if (!memcmp(text + i, query, query_size)) {
                found = i;
            }
        }
    }
    if (found == SIZE_MAX) {
        return false;
    }
    *start = 0;
    for (size_t i = 0; i < found; ++i) {
        if ((text[i] & 0xc0) != 0x80) {
            ++*start;
        }
    }
    *end = *start + aether_markdown_document_length(query);
    return true;
}

bool aether_markdown_document_edit(
    AetherMarkdownDocument *note, const char *text, int32_t cursor)
{
    if (strchr(text, '\r')) {
        return false;
    }
    if (strcmp(aether_markdown_document_text(note), text) == 0) {
        note->history[note->index].cursor = cursor;
        note->history[note->index].anchor = cursor;
        return true;
    }
    size_t size = strlen(text) + 1;
    if (size > AETHER_MARKDOWN_BYTES) {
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
    if (note->index == AETHER_MARKDOWN_HISTORY - 1) {
        free(note->history[0].text);
        memmove(note->history, note->history + 1,
                sizeof(AetherMarkdownRevision) * (AETHER_MARKDOWN_HISTORY - 1));
        --note->index;
    }
    note->history[++note->index] = (AetherMarkdownRevision){copy, cursor, cursor};
    ++note->change;
    note->last = note->index;
    return true;
}

bool aether_markdown_document_replace(
    AetherMarkdownDocument *note, int32_t first, int32_t last,
    const char *value)
{
    const char *text = aether_markdown_document_text(note);
    if (first < 0 || first > last ||
        last > aether_markdown_document_length(text)) {
        return false;
    }
    size_t start = aether_markdown_document_offset(text, first);
    const char *tail = text + aether_markdown_document_offset(text, last);
    size_t size = strlen(value);
    size_t rest = strlen(tail);
    char changed[AETHER_MARKDOWN_BYTES];
    if (size >= sizeof(changed) - start - rest) {
        return false;
    }
    memcpy(changed, text, start);
    memcpy(changed + start, value, size);
    memcpy(changed + start + size, tail, rest + 1);
    return aether_markdown_document_edit(
        note, changed, first + aether_markdown_document_length(value));
}

bool aether_markdown_document_step(AetherMarkdownDocument *note, int direction)
{
    int index = note->index + direction;
    if (index < 0 || index > note->last) {
        return false;
    }
    note->index = index;
    ++note->change;
    return true;
}

bool aether_markdown_document_dirty(const AetherMarkdownDocument *note)
{
    if (note->recovered || note->encoding != note->saved_encoding ||
        note->crlf != note->saved_crlf || note->bom != note->saved_bom) {
        return true;
    }
    return strcmp(aether_markdown_document_text(note), note->baseline) != 0;
}

bool aether_markdown_document_prepare_save(
    const AetherMarkdownDocument *note, AetherMarkdownStorageRequest *request)
{
    request->operation = AETHER_MARKDOWN_SAVE;
    request->encoding = note->encoding;
    request->crlf = note->crlf;
    request->bom = note->bom;
    request->replace = note->path[0] && !wcscmp(note->path, request->path);
    if (request->replace) {
        request->expected_count = note->disk_size;
        memcpy(request->expected, note->disk_baseline, note->disk_size);
    }
    size_t count = 0;
    if (note->bom && note->encoding == AETHER_MARKDOWN_ENCODING_UTF8) {
        memcpy(request->bytes, BOM, 3);
        count = 3;
    }
    for (const char *p = aether_markdown_document_text(note); *p; ++p) {
        bool cr = note->crlf && *p == '\n';
        if (count + (cr ? 2u : 1u) >= AETHER_MARKDOWN_DISK_BYTES) {
            return false;
        }
        if (cr) request->bytes[count++] = '\r';
        request->bytes[count++] = (unsigned char)*p;
    }
    request->bytes[count] = 0;
    request->byte_count = count;
    memcpy(request->text, aether_markdown_document_text(note),
           strlen(aether_markdown_document_text(note)) + 1);
    memcpy(request->saved_text, request->text, strlen(request->text) + 1);
    return true;
}

AetherMarkdownBlockKind aether_markdown_block_kind(
    const char *line, size_t length)
{
    size_t start = 0;
    if (!line) {
        return AETHER_MARKDOWN_BLOCK_TEXT;
    }
    while (start < length && (line[start] == ' ' || line[start] == '\t')) {
        ++start;
    }
    if (length - start >= 10 && !memcmp(line + start, "```mermaid", 10)) {
        return AETHER_MARKDOWN_BLOCK_MERMAID;
    }
    if (length - start >= 4 && line[start] == '[') {
        const char *close = memchr(line + start, ']', length - start);
        if (close && (size_t)(close - line) + 1 < length && close[1] == ':') {
            return AETHER_MARKDOWN_BLOCK_FOOTNOTE;
        }
    }
    if (length - start >= 6 && line[start] == '>' &&
        (line[start + 1] == ' ' || line[start + 1] == '\t') &&
        line[start + 2] == '[' && line[start + 3] == '!') {
        return AETHER_MARKDOWN_BLOCK_CALLOUT;
    }
    return AETHER_MARKDOWN_BLOCK_TEXT;
}

AetherMarkdownStorageResult aether_markdown_document_finish_storage(
    AetherMarkdownDocument *note, const AetherMarkdownStorageRequest *request)
{
    if (request->result != AETHER_MARKDOWN_DONE) {
        return request->result;
    }
    if (request->operation == AETHER_MARKDOWN_RENAME) {
        memcpy(note->path, request->destination, sizeof(note->path));
        return AETHER_MARKDOWN_DONE;
    }
    if (request->operation == AETHER_MARKDOWN_LOAD) {
        if (!aether_markdown_document_start(note, request->text, false)) {
            return AETHER_MARKDOWN_LIMIT;
        }
        note->encoding = note->saved_encoding = request->encoding;
        note->crlf = note->saved_crlf = request->crlf;
        note->bom = note->saved_bom = request->bom;
        note->disk_size = request->byte_count;
        memcpy(note->disk_baseline, request->bytes, request->byte_count);
    } else {
        memcpy(note->baseline, request->saved_text,
               strlen(request->saved_text) + 1);
        note->encoding = note->saved_encoding = request->encoding;
        note->crlf = note->saved_crlf = request->crlf;
        note->bom = note->saved_bom = request->bom;
        note->disk_size = request->byte_count;
        memcpy(note->disk_baseline, request->bytes, request->byte_count);
        note->recovered = false;
    }
    memcpy(note->path, request->path, sizeof(note->path));
    return AETHER_MARKDOWN_DONE;
}
