#include "aether/markdown/document.h"
#include "aether/markdown/storage.h"
#include "recovery.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int history(void)
{
    AetherMarkdownDocument note = {0};
    CHECK(aether_markdown_document_start(&note, "甲乙\r\n\r\n中间\r\n丙丁", false));
    CHECK(!aether_markdown_document_dirty(&note));
    CHECK(aether_markdown_document_offset(aether_markdown_document_text(&note), 2) == 6);
    note.history[0].anchor = 8;
    note.history[0].cursor = 1;
    CHECK(aether_markdown_document_replace(&note, 1, 8, "替换"));
    CHECK(!strcmp(aether_markdown_document_text(&note), "甲替换丁"));
    CHECK(note.history[note.index].cursor == 3);
    CHECK(aether_markdown_document_dirty(&note));
    CHECK(aether_markdown_document_step(&note, -1));
    CHECK(!strcmp(aether_markdown_document_text(&note), "甲乙\n\n中间\n丙丁"));
    CHECK(note.history[note.index].anchor == 8 && note.history[note.index].cursor == 1);
    CHECK(!aether_markdown_document_replace(&note, -1, 1, ""));
    CHECK(!aether_markdown_document_replace(&note, 8, 7, ""));
    CHECK(!aether_markdown_document_replace(&note, 0, 10, ""));
    AetherMarkdownStorageRequest restored = {0};
    CHECK(aether_markdown_document_prepare_save(&note, &restored));
    CHECK(!memcmp(restored.bytes, "甲乙\r\n\r\n中间\r\n丙丁", restored.byte_count));
    CHECK(!aether_markdown_document_dirty(&note));
    CHECK(aether_markdown_document_step(&note, 1));
    CHECK(!strcmp(aether_markdown_document_text(&note), "甲替换丁"));
    CHECK(aether_markdown_document_step(&note, -1));
    CHECK(aether_markdown_document_edit(&note, "分支", 2));
    CHECK(!aether_markdown_document_step(&note, 1));
    for (int i = 0; i < AETHER_MARKDOWN_HISTORY + 2; ++i) {
        CHECK(aether_markdown_document_edit(&note, i % 2 ? "上海" : "杭州", 2));
    }
    CHECK(aether_markdown_document_step(&note, -1));
    CHECK(!strcmp(aether_markdown_document_text(&note), "杭州"));
    CHECK(aether_markdown_document_start(&note, "甲乙\r\n\r\n丙丁", false));
    CHECK(aether_markdown_document_replace(&note, 3, 4, "")
          && !strcmp(aether_markdown_document_text(&note), "甲乙\n丙丁"));
    CHECK(aether_markdown_document_replace(&note, 2, 3, "")
          && !strcmp(aether_markdown_document_text(&note), "甲乙丙丁"));
    CHECK(aether_markdown_document_replace(&note, 1, 2, "")
          && !strcmp(aether_markdown_document_text(&note), "甲丙丁"));
    CHECK(aether_markdown_document_replace(&note, 1, 2, "")
          && !strcmp(aether_markdown_document_text(&note), "甲丁"));
    CHECK(aether_markdown_document_replace(&note, 1, 1, "\U00020000中"));
    CHECK(note.history[note.index].cursor == 3
          && !strcmp(aether_markdown_document_text(&note), "甲\U00020000中丁"));
    aether_markdown_document_clear(&note);
    return 0;
}

static int roundtrip(const wchar_t *dir)
{
    AetherMarkdownStorageRequest request = {0};
    AetherMarkdownDocument first = {0};
    AetherMarkdownDocument other = {0};
    CHECK(swprintf_s(request.path, AETHER_MARKDOWN_PATH, L"%ls\\测试.md", dir) > 0);
    CHECK(aether_markdown_document_start(&first, "\xef\xbb\xbf# 春天\r\n", false));
    CHECK(aether_markdown_document_edit(&first, "# 雨声\n", 5));
    CHECK(aether_markdown_document_prepare_save(&first, &request));
    CHECK(!memcmp(request.bytes, "\xef\xbb\xbf# 雨声\r\n", request.byte_count));
    aether_markdown_storage_execute(&request);
    CHECK(aether_markdown_document_finish_storage(&first, &request) == AETHER_MARKDOWN_DONE);
    CHECK(!aether_markdown_document_dirty(&first));
    request.operation = AETHER_MARKDOWN_LOAD;
    aether_markdown_storage_execute(&request);
    CHECK(aether_markdown_document_finish_storage(&other, &request) == AETHER_MARKDOWN_DONE);
    CHECK(!strcmp(aether_markdown_document_text(&other), "# 雨声\n"));
    CHECK(aether_markdown_document_edit(&other, "外部版本", 4));
    CHECK(aether_markdown_document_prepare_save(&other, &request));
    aether_markdown_storage_execute(&request);
    CHECK(aether_markdown_document_finish_storage(&other, &request) == AETHER_MARKDOWN_DONE);
    CHECK(aether_markdown_document_edit(&first, "本地版本", 4));
    CHECK(aether_markdown_document_prepare_save(&first, &request));
    aether_markdown_storage_execute(&request);
    CHECK(aether_markdown_document_finish_storage(&first, &request) == AETHER_MARKDOWN_CONFLICT);
    CHECK(aether_markdown_document_dirty(&first));
    CHECK(swprintf_s(request.path, AETHER_MARKDOWN_PATH, L"%ls\\另存.md", dir) > 0);
    CHECK(aether_markdown_document_prepare_save(&first, &request));
    CHECK(aether_markdown_document_edit(&first, "下一版本", 4));
    aether_markdown_storage_execute(&request);
    CHECK(aether_markdown_document_finish_storage(&first, &request) == AETHER_MARKDOWN_DONE);
    CHECK(aether_markdown_document_dirty(&first));
    CHECK(!wcscmp(first.path, request.path));
    request.operation = AETHER_MARKDOWN_LOAD;
    aether_markdown_storage_execute(&request);
    CHECK(request.result == AETHER_MARKDOWN_DONE);
    CHECK(request.byte_count == sizeof("\xef\xbb\xbf本地版本") - 1 &&
          !memcmp(request.bytes, "\xef\xbb\xbf本地版本", request.byte_count));
    CHECK(DeleteFileW(first.path));
    memcpy(request.path, other.path, sizeof(other.path));
    aether_markdown_storage_execute(&request);
    CHECK(request.result == AETHER_MARKDOWN_DONE);
    CHECK(request.byte_count == sizeof("\xef\xbb\xbf外部版本") - 1 &&
          !memcmp(request.bytes, "\xef\xbb\xbf外部版本", request.byte_count));
    CHECK(DeleteFileW(other.path));
    aether_markdown_document_clear(&first);
    aether_markdown_document_clear(&other);
    return 0;
}

static int rename_note(const wchar_t *dir)
{
    AetherMarkdownDocument note = {0};
    AetherMarkdownStorageRequest req = {0}, other = {0};
    CHECK(swprintf_s(req.path, AETHER_MARKDOWN_PATH, L"%ls\\原名.md", dir) > 0);
    CHECK(swprintf_s(req.destination, AETHER_MARKDOWN_PATH, L"%ls\\改名.md", dir) > 0);
    CHECK(swprintf_s(other.path, AETHER_MARKDOWN_PATH, L"%ls\\冲突.md", dir) > 0);
    CHECK(aether_markdown_document_start(&note, "原文", true));
    CHECK(aether_markdown_document_prepare_save(&note, &req));
    aether_markdown_storage_execute(&req);
    CHECK(aether_markdown_document_finish_storage(&note, &req) == AETHER_MARKDOWN_DONE);
    CHECK(aether_markdown_document_edit(&note, "修改未保存", 5));
    req.operation = AETHER_MARKDOWN_RENAME;
    memcpy(req.expected, "外部版本", sizeof("外部版本"));
    req.expected_count = strlen("外部版本");
    aether_markdown_storage_execute(&req);
    CHECK(aether_markdown_document_finish_storage(&note, &req) == AETHER_MARKDOWN_CONFLICT);
    CHECK(GetFileAttributesW(req.path) != INVALID_FILE_ATTRIBUTES);
    CHECK(GetFileAttributesW(req.destination) == INVALID_FILE_ATTRIBUTES);

    CHECK(aether_markdown_document_prepare_save(&note, &other));
    aether_markdown_storage_execute(&other);
    CHECK(other.result == AETHER_MARKDOWN_DONE);
    wchar_t dest[AETHER_MARKDOWN_PATH];
    memcpy(dest, req.destination, sizeof(dest));
    memcpy(req.destination, other.path, sizeof(req.destination));
    memcpy(req.expected, "原文", sizeof("原文"));
    req.expected_count = strlen("原文");
    aether_markdown_storage_execute(&req);
    CHECK(aether_markdown_document_finish_storage(&note, &req) == AETHER_MARKDOWN_CONFLICT);
    other.operation = AETHER_MARKDOWN_LOAD;
    aether_markdown_storage_execute(&other);
    CHECK(other.result == AETHER_MARKDOWN_DONE &&
          other.byte_count == sizeof("修改未保存") - 1 &&
          !memcmp(other.bytes, "修改未保存", other.byte_count));
    CHECK(DeleteFileW(other.path));

    CHECK(swprintf_s(req.destination, AETHER_MARKDOWN_PATH, L"%ls\\..\\越界.md", dir) > 0);
    aether_markdown_storage_execute(&req);
    CHECK(aether_markdown_document_finish_storage(&note, &req) == AETHER_MARKDOWN_INVALID_TEXT);
    memcpy(req.destination, dest, sizeof(req.destination));
    aether_markdown_storage_execute(&req);
    CHECK(aether_markdown_document_finish_storage(&note, &req) == AETHER_MARKDOWN_DONE);
    CHECK(GetFileAttributesW(req.path) == INVALID_FILE_ATTRIBUTES);
    CHECK(!wcscmp(note.path, dest) && aether_markdown_document_dirty(&note));
    CHECK(!strcmp(aether_markdown_document_text(&note), "修改未保存"));
    memcpy(req.path, note.path, sizeof(req.path));
    req.operation = AETHER_MARKDOWN_LOAD;
    aether_markdown_storage_execute(&req);
    CHECK(req.result == AETHER_MARKDOWN_DONE &&
          req.byte_count == sizeof("原文") - 1 &&
          !memcmp(req.bytes, "原文", req.byte_count));
    CHECK(DeleteFileW(note.path));
    aether_markdown_document_clear(&note);
    return 0;
}

static int recovery(const wchar_t *dir)
{
    /* This test owns its process environment and the newly created directory. */
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA", dir));
    wchar_t aether[AETHER_MARKDOWN_PATH], verse[AETHER_MARKDOWN_PATH], root[AETHER_MARKDOWN_PATH];
    CHECK(_snwprintf_s(aether, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls\\Aether", dir) > 0);
    CHECK(_snwprintf_s(verse, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls\\Verse", aether) > 0);
    CHECK(_snwprintf_s(root, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls\\recovery", verse) > 0);
    CHECK(CreateDirectoryW(aether, NULL));
    RecoveryRecord record = {0};
    CHECK(recovery_next(0, &record) == RECOVERY_NOT_FOUND);
    CHECK(recovery_read(L"", L"missing", &record) == RECOVERY_NOT_FOUND);
    CHECK(GetFileAttributesW(verse) == INVALID_FILE_ATTRIBUTES);

    AetherMarkdownStorageRequest original = {0};
    CHECK(_snwprintf_s(original.path, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls\\原文.md", dir) > 0);
    original.operation = AETHER_MARKDOWN_SAVE;
    memcpy(original.text, "disk", sizeof("disk"));
    original.encoding = AETHER_MARKDOWN_ENCODING_UTF8;
    aether_markdown_storage_execute(&original);
    CHECK(original.result == AETHER_MARKDOWN_DONE);
    CHECK(recovery_write(original.path, NULL, "雨\n\U00020000", 3) == RECOVERY_DONE);
    CHECK(recovery_read(original.path, NULL, &record) == RECOVERY_DONE);
    CHECK(!wcscmp(record.path, original.path) && !record.key[0]);
    CHECK(!strcmp(record.text, "雨\n\U00020000") && record.cursor == 3 && record.id);
    uint64_t first_id = record.id;
    CHECK(recovery_write(original.path, NULL, "新版本", 2) == RECOVERY_DONE);
    CHECK(recovery_write(original.path, NULL, "\xc0\x80", 0) == RECOVERY_INVALID);
    CHECK(recovery_write(original.path, NULL, "a\r\nb", 1) == RECOVERY_INVALID);
    CHECK(recovery_write(original.path, NULL, "甲", 2) == RECOVERY_INVALID);
    CHECK(recovery_read(original.path, NULL, &record) == RECOVERY_DONE);
    CHECK(!strcmp(record.text, "新版本") && record.cursor == 2 && record.id > first_id);
    CHECK(recovery_next(0, &record) == RECOVERY_NOT_FOUND);
    CHECK(recovery_remove(original.path, NULL) == RECOVERY_DONE);
    CHECK(recovery_remove(original.path, NULL) == RECOVERY_NOT_FOUND);
    original.operation = AETHER_MARKDOWN_LOAD;
    aether_markdown_storage_execute(&original);
    CHECK(original.result == AETHER_MARKDOWN_DONE &&
          original.byte_count == sizeof("disk") - 1 &&
          !memcmp(original.bytes, "disk", original.byte_count));
    CHECK(DeleteFileW(original.path));

    const wchar_t *key = L"..\\会话:1/草稿";
    CHECK(recovery_write(L"", L"", "", 0) == RECOVERY_INVALID);
    CHECK(recovery_write(NULL, key, "", 0) == RECOVERY_INVALID);
    wchar_t too_long[AETHER_MARKDOWN_PATH];
    wmemset(too_long, L'x', AETHER_MARKDOWN_PATH);
    CHECK(recovery_write(L"", too_long, "", 0) == RECOVERY_LIMIT);
    char text[AETHER_MARKDOWN_BYTES];
    memset(text, 'a', sizeof(text));
    CHECK(recovery_write(L"", key, text, 0) == RECOVERY_LIMIT);
    text[AETHER_MARKDOWN_BYTES - 1] = 0;
    CHECK(recovery_write(L"", key, text, AETHER_MARKDOWN_BYTES - 1) == RECOVERY_DONE);
    CHECK(recovery_read(L"", key, &record) == RECOVERY_DONE);
    CHECK(!record.path[0] && !wcscmp(record.key, key));
    CHECK(!strcmp(record.text, text) && record.cursor == AETHER_MARKDOWN_BYTES - 1);

    wchar_t pattern[AETHER_MARKDOWN_PATH], sidecar[AETHER_MARKDOWN_PATH];
    CHECK(_snwprintf_s(pattern, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls\\u-*.rec", root) > 0);
    WIN32_FIND_DATAW entry;
    HANDLE search = FindFirstFileW(pattern, &entry);
    CHECK(search != INVALID_HANDLE_VALUE);
    CHECK(FindClose(search));
    CHECK(_snwprintf_s(sidecar, AETHER_MARKDOWN_PATH, _TRUNCATE,
                       L"%ls\\%ls", root, entry.cFileName) > 0);
    /* Deny replacement but not reads: a failed publish must leave the old record. */
    HANDLE file = CreateFileW(sidecar, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(file != INVALID_HANDLE_VALUE);
    CHECK(recovery_write(L"", key, "replacement", 0) == RECOVERY_IO_ERROR);
    CHECK(CloseHandle(file));
    CHECK(recovery_read(L"", key, &record) == RECOVERY_DONE && !strcmp(record.text, text));

    file = CreateFileW(sidecar, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(file != INVALID_HANDLE_VALUE);
    LARGE_INTEGER offset;
    offset.QuadPart = -1;
    CHECK(SetFilePointerEx(file, offset, NULL, FILE_END));
    DWORD written = 0;
    CHECK(WriteFile(file, "b", 1, &written, NULL) && written == 1);
    CHECK(CloseHandle(file));
    CHECK(recovery_read(L"", key, &record) == RECOVERY_INVALID);
    CHECK(!strcmp(record.text, text));
    file = CreateFileW(sidecar, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(file != INVALID_HANDLE_VALUE);
    CHECK(WriteFile(file, "IKR1", 4, &written, NULL) && written == 4);
    CHECK(CloseHandle(file));
    CHECK(recovery_read(L"", key, &record) == RECOVERY_INVALID);

    /* The truncated draft must not hide either of the two healthy drafts. */
    CHECK(recovery_write(L"", L"tab:1", "", 0) == RECOVERY_DONE);
    CHECK(recovery_write(L"", L"tab:2", "末行\n", 3) == RECOVERY_DONE);
    CHECK(recovery_next(0, &record) == RECOVERY_DONE);
    CHECK(!wcscmp(record.key, L"tab:1") && !record.text[0] && !record.cursor);
    first_id = record.id;
    CHECK(recovery_remove(L"", record.key) == RECOVERY_DONE);
    CHECK(recovery_next(first_id, &record) == RECOVERY_DONE);
    CHECK(record.id > first_id && !wcscmp(record.key, L"tab:2"));
    CHECK(!strcmp(record.text, "末行\n") && record.cursor == 3);
    CHECK(recovery_next(record.id, &record) == RECOVERY_NOT_FOUND);
    CHECK(recovery_remove(L"", record.key) == RECOVERY_DONE);
    CHECK(recovery_next(0, &record) == RECOVERY_NOT_FOUND);
    file = CreateFileW(sidecar, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(file != INVALID_HANDLE_VALUE);
    offset.QuadPart = AETHER_MARKDOWN_BYTES * 2;
    CHECK(SetFilePointerEx(file, offset, NULL, FILE_BEGIN));
    CHECK(SetEndOfFile(file));
    CHECK(CloseHandle(file));
    CHECK(recovery_read(L"", key, &record) == RECOVERY_LIMIT);
    CHECK(recovery_write(L"", key, "replacement", 0) == RECOVERY_LIMIT);
    CHECK(DeleteFileW(sidecar));
    CHECK(recovery_write(L"", L"different", "draft", 1) == RECOVERY_DONE);
    search = FindFirstFileW(pattern, &entry);
    CHECK(search != INVALID_HANDLE_VALUE);
    CHECK(FindClose(search));
    wchar_t other[AETHER_MARKDOWN_PATH];
    CHECK(_snwprintf_s(other, AETHER_MARKDOWN_PATH, _TRUNCATE,
                       L"%ls\\%ls", root, entry.cFileName) > 0);
    CHECK(MoveFileW(other, sidecar));
    CHECK(recovery_read(L"", key, &record) == RECOVERY_INVALID);
    CHECK(recovery_next(0, &record) == RECOVERY_NOT_FOUND);
    CHECK(recovery_remove(L"", key) == RECOVERY_INVALID);
    CHECK(DeleteFileW(sidecar));
    CHECK(RemoveDirectoryW(root));
    CHECK(RemoveDirectoryW(verse));
    CHECK(RemoveDirectoryW(aether));
    return 0;
}

int main(void)
{
    int result = history();
    if (result) {
        return result;
    }
    wchar_t dir[AETHER_MARKDOWN_PATH];
    CHECK(swprintf_s(dir, AETHER_MARKDOWN_PATH, L"verse-%lu", GetCurrentProcessId()) > 0);
    CHECK(CreateDirectoryW(dir, NULL));
    wchar_t path[AETHER_MARKDOWN_PATH];
    DWORD n = GetFullPathNameW(dir, AETHER_MARKDOWN_PATH, path, NULL);
    CHECK(n && n < AETHER_MARKDOWN_PATH);
    result = roundtrip(path);
    if (result) {
        fprintf(stderr, "roundtrip failed at line %d\n", result);
        return result;
    }
    result = rename_note(path);
    if (result) {
        fprintf(stderr, "rename failed at line %d\n", result);
        return result;
    }
    result = recovery(path);
    if (result) {
        fprintf(stderr, "recovery failed at line %d\n", result);
        return result;
    }
    CHECK(RemoveDirectoryW(dir));
    return 0;
}
