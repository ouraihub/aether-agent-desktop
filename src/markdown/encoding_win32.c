#include "aether/markdown/storage.h"

#include <windows.h>
#include <limits.h>
#include <string.h>

static const UINT code_pages[AETHER_MARKDOWN_ENCODING_COUNT] = {
    CP_UTF8, 936, 54936, 950, 932, 51932, 949, 1252, 28591, 1200, 1201
};

static AetherMarkdownStorageResult validate_lines(char *text, size_t length,
                                                   bool *crlf)
{
    bool has_crlf = false;
    for (size_t i = 0; i + 1 < length; ++i) {
        if (text[i] == '\r' && text[i + 1] == '\n') has_crlf = true;
    }
    for (size_t i = 0; i < length; ++i) {
        if (text[i] == '\r') {
            if (i + 1 >= length || text[i + 1] != '\n') {
                return AETHER_MARKDOWN_INVALID_TEXT;
            }
            ++i;
        } else if (has_crlf && text[i] == '\n' &&
                   (i == 0 || text[i - 1] != '\r')) {
            return AETHER_MARKDOWN_INVALID_TEXT;
        }
    }
    *crlf = has_crlf;
    return AETHER_MARKDOWN_DONE;
}

static AetherMarkdownStorageResult wide_to_utf8(const wchar_t *wide, int count,
                                                 char *text)
{
    int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, count,
                                    text, AETHER_MARKDOWN_BYTES - 1, NULL, NULL);
    if (bytes <= 0 || bytes >= AETHER_MARKDOWN_BYTES) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    text[bytes] = 0;
    return AETHER_MARKDOWN_DONE;
}

AetherMarkdownStorageResult aether_markdown_decode(
    const unsigned char *bytes, size_t size, AetherMarkdownEncoding selected, char *text,
    AetherMarkdownEncoding *encoding, bool *crlf, bool *bom)
{
    const unsigned char *input = bytes;
    size_t count = size;
    AetherMarkdownEncoding detected = selected;
    if (size >= 3 && !memcmp(bytes, "\xef\xbb\xbf", 3)) {
        detected = AETHER_MARKDOWN_ENCODING_UTF8;
        *bom = true;
        input += 3;
        count -= 3;
    } else if (size >= 2 && bytes[0] == 0xff && bytes[1] == 0xfe) {
        detected = AETHER_MARKDOWN_ENCODING_UTF16_LE;
        *bom = true;
        input += 2;
        count -= 2;
    } else if (size >= 2 && bytes[0] == 0xfe && bytes[1] == 0xff) {
        detected = AETHER_MARKDOWN_ENCODING_UTF16_BE;
        *bom = true;
        input += 2;
        count -= 2;
    } else {
        *bom = false;
    }
    if (detected >= AETHER_MARKDOWN_ENCODING_COUNT || count > INT_MAX) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    UINT page = code_pages[detected];
    if ((page == 1200 || page == 1201) && (count & 1u)) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    if (page != 1200 && page != 1201 && memchr(input, 0, count)) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    if (!count) {
        text[0] = 0;
        *encoding = detected;
        *crlf = false;
        return AETHER_MARKDOWN_DONE;
    }
    if (page == 1200 || page == 1201) {
        if (count / 2 >= AETHER_MARKDOWN_BYTES) {
            return AETHER_MARKDOWN_LIMIT;
        }
        wchar_t wide[AETHER_MARKDOWN_BYTES];
        size_t units = count / 2;
        for (size_t i = 0; i < units; ++i) {
            wide[i] = page == 1200 ?
                (wchar_t)((uint16_t)input[i * 2] |
                ((uint16_t)input[i * 2 + 1] << 8)) :
                (wchar_t)(((uint16_t)input[i * 2] << 8) |
                (uint16_t)input[i * 2 + 1]);
        }
        for (size_t i = 0; i < units; ++i) {
            if (wide[i] >= 0xd800 && wide[i] <= 0xdbff) {
                if (i + 1 >= units || wide[i + 1] < 0xdc00 ||
                    wide[i + 1] > 0xdfff) {
                    return AETHER_MARKDOWN_INVALID_TEXT;
                }
                ++i;
            } else if (wide[i] >= 0xdc00 && wide[i] <= 0xdfff) {
                return AETHER_MARKDOWN_INVALID_TEXT;
            }
        }
        AetherMarkdownStorageResult result = wide_to_utf8(
            wide, (int)units, text);
        if (result != AETHER_MARKDOWN_DONE) return result;
        result = validate_lines(text, strlen(text), crlf);
        if (result != AETHER_MARKDOWN_DONE) return result;
        *encoding = detected;
        return AETHER_MARKDOWN_DONE;
    }
    int chars = MultiByteToWideChar(page,
        page == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0, (const char *)input,
        (int)count, NULL, 0);
    if (chars <= 0 || chars >= AETHER_MARKDOWN_BYTES) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    wchar_t wide[AETHER_MARKDOWN_BYTES];
    if (MultiByteToWideChar(page, page == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0,
            (const char *)input, (int)count, wide, chars) != chars) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    AetherMarkdownStorageResult result = wide_to_utf8(wide, chars, text);
    if (result != AETHER_MARKDOWN_DONE) return result;
    result = validate_lines(text, strlen(text), crlf);
    if (result != AETHER_MARKDOWN_DONE) return result;
    *encoding = detected;
    return AETHER_MARKDOWN_DONE;
}

AetherMarkdownStorageResult aether_markdown_encode(
    const char *text, AetherMarkdownEncoding encoding, bool crlf, bool bom,
    unsigned char *bytes, size_t capacity, size_t *size)
{
    if (encoding >= AETHER_MARKDOWN_ENCODING_COUNT) return AETHER_MARKDOWN_INVALID_TEXT;
    size_t text_length = strlen(text);
    if (text_length >= AETHER_MARKDOWN_BYTES) return AETHER_MARKDOWN_LIMIT;
    char normalized[AETHER_MARKDOWN_BYTES];
    size_t used = 0;
    for (size_t i = 0; i < text_length; ++i) {
        if (crlf && text[i] == '\n') {
            if (used >= sizeof(normalized) - 1) return AETHER_MARKDOWN_LIMIT;
            normalized[used++] = '\r';
        }
        if (used >= sizeof(normalized) - 1) return AETHER_MARKDOWN_LIMIT;
        normalized[used++] = text[i];
    }
    normalized[used] = 0;
    wchar_t wide[AETHER_MARKDOWN_BYTES];
    int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, normalized,
                                    (int)used, wide, AETHER_MARKDOWN_BYTES - 1);
    if (used && chars <= 0) return AETHER_MARKDOWN_INVALID_TEXT;
    UINT page = code_pages[encoding];
    size_t offset = 0;
    if (bom && encoding == AETHER_MARKDOWN_ENCODING_UTF8) {
        if (capacity < 3) return AETHER_MARKDOWN_LIMIT;
        memcpy(bytes, "\xef\xbb\xbf", 3);
        offset = 3;
    } else if (bom && encoding == AETHER_MARKDOWN_ENCODING_UTF16_LE) {
        if (capacity < 2) return AETHER_MARKDOWN_LIMIT;
        bytes[0] = 0xff; bytes[1] = 0xfe; offset = 2;
    } else if (bom && encoding == AETHER_MARKDOWN_ENCODING_UTF16_BE) {
        if (capacity < 2) return AETHER_MARKDOWN_LIMIT;
        bytes[0] = 0xfe; bytes[1] = 0xff; offset = 2;
    }
    if (offset > capacity || capacity - offset > INT_MAX) {
        return AETHER_MARKDOWN_LIMIT;
    }
    if (page == 1200 || page == 1201) {
        size_t required = (size_t)chars * 2;
        if (required > capacity - offset) return AETHER_MARKDOWN_LIMIT;
        for (int i = 0; i < chars; ++i) {
            uint16_t unit = (uint16_t)wide[i];
            if (page == 1200) {
                bytes[offset + (size_t)i * 2] = (unsigned char)unit;
                bytes[offset + (size_t)i * 2 + 1] =
                    (unsigned char)(unit >> 8);
            } else {
                bytes[offset + (size_t)i * 2] = (unsigned char)(unit >> 8);
                bytes[offset + (size_t)i * 2 + 1] = (unsigned char)unit;
            }
        }
        *size = offset + required;
        return AETHER_MARKDOWN_DONE;
    }
    BOOL substituted = FALSE;
    DWORD flags = page == CP_UTF8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
    int output = WideCharToMultiByte(page, flags, wide, chars,
        (char *)bytes + offset, (int)(capacity - offset), NULL,
        page == CP_UTF8 ? NULL : &substituted);
    if (output < 0 || (output == 0 && chars) || substituted) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    *size = offset + (size_t)output;
    return AETHER_MARKDOWN_DONE;
}
