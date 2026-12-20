#include "aether/markdown/storage.h"

#include <string.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int utf8_roundtrip(void)
{
    unsigned char bytes[AETHER_MARKDOWN_DISK_BYTES];
    char text[AETHER_MARKDOWN_BYTES];
    size_t size = 0;
    AetherMarkdownEncoding encoding = AETHER_MARKDOWN_ENCODING_COUNT;
    bool crlf = false;
    bool bom = false;
    CHECK(aether_markdown_encode("甲\n🙂", AETHER_MARKDOWN_ENCODING_UTF8, true, true,
        bytes, sizeof(bytes), &size) == AETHER_MARKDOWN_DONE);
    CHECK(size == strlen("\xef\xbb\xbf甲\r\n🙂"));
    CHECK(!memcmp(bytes, "\xef\xbb\xbf甲\r\n🙂", size));
    CHECK(aether_markdown_decode(bytes, size, AETHER_MARKDOWN_ENCODING_WINDOWS_1252, text,
        &encoding, &crlf, &bom) == AETHER_MARKDOWN_DONE);
    CHECK(encoding == AETHER_MARKDOWN_ENCODING_UTF8 && bom && crlf);
    CHECK(!strcmp(text, "甲\r\n🙂"));
    return 0;
}

static int utf16_roundtrip(void)
{
    unsigned char bytes[AETHER_MARKDOWN_DISK_BYTES];
    char text[AETHER_MARKDOWN_BYTES];
    size_t size = 0;
    AetherMarkdownEncoding encoding = AETHER_MARKDOWN_ENCODING_COUNT;
    bool crlf = false;
    bool bom = false;
    CHECK(aether_markdown_encode("中文\n", AETHER_MARKDOWN_ENCODING_UTF16_BE, true, true,
        bytes, sizeof(bytes), &size) == AETHER_MARKDOWN_DONE);
    CHECK(bytes[0] == 0xfe && bytes[1] == 0xff);
    CHECK(aether_markdown_decode(bytes, size, AETHER_MARKDOWN_ENCODING_UTF8, text, &encoding,
        &crlf, &bom) == AETHER_MARKDOWN_DONE);
    CHECK(encoding == AETHER_MARKDOWN_ENCODING_UTF16_BE && bom && crlf);
    CHECK(!strcmp(text, "中文\r\n"));
    return 0;
}

static int rejects_loss(void)
{
    unsigned char bytes[AETHER_MARKDOWN_DISK_BYTES];
    size_t size = 0;
    CHECK(aether_markdown_encode("🙂", AETHER_MARKDOWN_ENCODING_GBK, false, false,
        bytes, sizeof(bytes), &size) == AETHER_MARKDOWN_INVALID_TEXT);
    CHECK(aether_markdown_encode("a\rb", AETHER_MARKDOWN_ENCODING_UTF8, false, false,
        bytes, sizeof(bytes), &size) == AETHER_MARKDOWN_DONE);
    return 0;
}

int main(void)
{
    int result = utf8_roundtrip();
    if (result == 0) result = utf16_roundtrip();
    if (result == 0) result = rejects_loss();
    return result;
}
