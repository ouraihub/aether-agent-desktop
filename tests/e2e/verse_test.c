#include "notebook.h"
#include "recovery.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int history(void)
{
    Note note = {0};
    CHECK(note_start(&note, "甲乙\r\n\r\n中间\r\n丙丁", false));
    CHECK(!note_dirty(&note));
    CHECK(note_offset(note_text(&note), 2) == 6);
    note.history[0].anchor = 8;
    note.history[0].cursor = 1;
    CHECK(note_replace(&note, 1, 8, "替换"));
    CHECK(!strcmp(note_text(&note), "甲替换丁"));
    CHECK(note.history[note.index].cursor == 3);
    CHECK(note_dirty(&note));
    CHECK(note_step(&note, -1));
    CHECK(!strcmp(note_text(&note), "甲乙\n\n中间\n丙丁"));
    CHECK(note.history[note.index].anchor == 8 && note.history[note.index].cursor == 1);
    CHECK(!note_replace(&note, -1, 1, ""));
    CHECK(!note_replace(&note, 8, 7, ""));
    CHECK(!note_replace(&note, 0, 10, ""));
    NoteRequest restored = {0};
    CHECK(note_prepare(&note, &restored));
    CHECK(!strcmp(restored.bytes, "甲乙\r\n\r\n中间\r\n丙丁"));
    CHECK(!note_dirty(&note));
    CHECK(note_step(&note, 1));
    CHECK(!strcmp(note_text(&note), "甲替换丁"));
    CHECK(note_step(&note, -1));
    CHECK(note_edit(&note, "分支", 2));
    CHECK(!note_step(&note, 1));
    for (int i = 0; i < NOTE_HISTORY + 2; ++i) {
        CHECK(note_edit(&note, i % 2 ? "上海" : "杭州", 2));
    }
    CHECK(note_step(&note, -1));
    CHECK(!strcmp(note_text(&note), "杭州"));
    CHECK(note_start(&note, "甲乙\r\n\r\n丙丁", false));
    CHECK(note_replace(&note, 3, 4, "") && !strcmp(note_text(&note), "甲乙\n丙丁"));
    CHECK(note_replace(&note, 2, 3, "") && !strcmp(note_text(&note), "甲乙丙丁"));
    CHECK(note_replace(&note, 1, 2, "") && !strcmp(note_text(&note), "甲丙丁"));
    CHECK(note_replace(&note, 1, 2, "") && !strcmp(note_text(&note), "甲丁"));
    CHECK(note_replace(&note, 1, 1, "\U00020000中"));
    CHECK(note.history[note.index].cursor == 3 && !strcmp(note_text(&note), "甲\U00020000中丁"));
    note_clear(&note);
    return 0;
}

static int roundtrip(const wchar_t *dir)
{
    NoteRequest request = {0};
    Note first = {0};
    Note other = {0};
    CHECK(swprintf_s(request.path, NOTE_PATH, L"%ls\\测试.md", dir) > 0);
    CHECK(note_start(&first, "\xef\xbb\xbf# 春天\r\n", false));
    CHECK(note_edit(&first, "# 雨声\n", 5));
    CHECK(note_prepare(&first, &request));
    CHECK(!strcmp(request.bytes, "\xef\xbb\xbf# 雨声\r\n"));
    note_execute(&request);
    CHECK(note_finish(&first, &request) == DONE);
    CHECK(!note_dirty(&first));
    request.operation = LOAD;
    note_execute(&request);
    CHECK(note_finish(&other, &request) == DONE);
    CHECK(!strcmp(note_text(&other), "# 雨声\n"));
    CHECK(note_edit(&other, "外部版本", 4));
    CHECK(note_prepare(&other, &request));
    note_execute(&request);
    CHECK(note_finish(&other, &request) == DONE);
    CHECK(note_edit(&first, "本地版本", 4));
    CHECK(note_prepare(&first, &request));
    note_execute(&request);
    CHECK(note_finish(&first, &request) == CONFLICT);
    CHECK(note_dirty(&first));
    CHECK(swprintf_s(request.path, NOTE_PATH, L"%ls\\另存.md", dir) > 0);
    CHECK(note_prepare(&first, &request));
    CHECK(note_edit(&first, "下一版本", 4));
    note_execute(&request);
    CHECK(note_finish(&first, &request) == DONE);
    CHECK(note_dirty(&first));
    CHECK(!wcscmp(first.path, request.path));
    request.operation = LOAD;
    note_execute(&request);
    CHECK(request.result == DONE);
    CHECK(!strcmp(request.bytes, "\xef\xbb\xbf本地版本"));
    CHECK(DeleteFileW(first.path));
    memcpy(request.path, other.path, sizeof(other.path));
    note_execute(&request);
    CHECK(request.result == DONE);
    CHECK(!strcmp(request.bytes, "\xef\xbb\xbf外部版本"));
    CHECK(DeleteFileW(other.path));
    note_clear(&first);
    note_clear(&other);
    return 0;
}

static int recovery(const wchar_t *dir)
{
    /* This test owns its process environment and the newly created directory. */
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA", dir));
    wchar_t aether[NOTE_PATH], inkora[NOTE_PATH], root[NOTE_PATH];
    CHECK(_snwprintf_s(aether, NOTE_PATH, _TRUNCATE, L"%ls\\Aether", dir) > 0);
    CHECK(_snwprintf_s(inkora, NOTE_PATH, _TRUNCATE, L"%ls\\Inkora", aether) > 0);
    CHECK(_snwprintf_s(root, NOTE_PATH, _TRUNCATE, L"%ls\\recovery", inkora) > 0);
    CHECK(CreateDirectoryW(aether, NULL));
    RecoveryRecord record = {0};
    CHECK(recovery_next(0, &record) == RECOVERY_NOT_FOUND);
    CHECK(recovery_read(L"", L"missing", &record) == RECOVERY_NOT_FOUND);
    CHECK(GetFileAttributesW(inkora) == INVALID_FILE_ATTRIBUTES);

    NoteRequest original = {0};
    CHECK(_snwprintf_s(original.path, NOTE_PATH, _TRUNCATE, L"%ls\\原文.md", dir) > 0);
    original.operation = SAVE;
    memcpy(original.bytes, "disk", sizeof("disk"));
    note_execute(&original);
    CHECK(original.result == DONE);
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
    original.operation = LOAD;
    note_execute(&original);
    CHECK(original.result == DONE && !strcmp(original.bytes, "disk"));
    CHECK(DeleteFileW(original.path));

    const wchar_t *key = L"..\\会话:1/草稿";
    CHECK(recovery_write(L"", L"", "", 0) == RECOVERY_INVALID);
    CHECK(recovery_write(NULL, key, "", 0) == RECOVERY_INVALID);
    wchar_t too_long[NOTE_PATH];
    wmemset(too_long, L'x', NOTE_PATH);
    CHECK(recovery_write(L"", too_long, "", 0) == RECOVERY_LIMIT);
    char text[NOTE_BYTES];
    memset(text, 'a', sizeof(text));
    CHECK(recovery_write(L"", key, text, 0) == RECOVERY_LIMIT);
    text[NOTE_BYTES - 1] = 0;
    CHECK(recovery_write(L"", key, text, NOTE_BYTES - 1) == RECOVERY_DONE);
    CHECK(recovery_read(L"", key, &record) == RECOVERY_DONE);
    CHECK(!record.path[0] && !wcscmp(record.key, key));
    CHECK(!strcmp(record.text, text) && record.cursor == NOTE_BYTES - 1);

    wchar_t pattern[NOTE_PATH], sidecar[NOTE_PATH];
    CHECK(_snwprintf_s(pattern, NOTE_PATH, _TRUNCATE, L"%ls\\u-*.rec", root) > 0);
    WIN32_FIND_DATAW entry;
    HANDLE search = FindFirstFileW(pattern, &entry);
    CHECK(search != INVALID_HANDLE_VALUE);
    CHECK(FindClose(search));
    CHECK(_snwprintf_s(sidecar, NOTE_PATH, _TRUNCATE, L"%ls\\%ls", root, entry.cFileName) > 0);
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
    offset.QuadPart = NOTE_BYTES * 2;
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
    wchar_t other[NOTE_PATH];
    CHECK(_snwprintf_s(other, NOTE_PATH, _TRUNCATE, L"%ls\\%ls", root, entry.cFileName) > 0);
    CHECK(MoveFileW(other, sidecar));
    CHECK(recovery_read(L"", key, &record) == RECOVERY_INVALID);
    CHECK(recovery_next(0, &record) == RECOVERY_NOT_FOUND);
    CHECK(recovery_remove(L"", key) == RECOVERY_INVALID);
    CHECK(DeleteFileW(sidecar));
    CHECK(RemoveDirectoryW(root));
    CHECK(RemoveDirectoryW(inkora));
    CHECK(RemoveDirectoryW(aether));
    return 0;
}

int main(void)
{
    int result = history();
    if (result) {
        return result;
    }
    wchar_t dir[NOTE_PATH];
    CHECK(swprintf_s(dir, NOTE_PATH, L"verse-%lu", GetCurrentProcessId()) > 0);
    CHECK(CreateDirectoryW(dir, NULL));
    wchar_t path[NOTE_PATH];
    DWORD n = GetFullPathNameW(dir, NOTE_PATH, path, NULL);
    CHECK(n && n < NOTE_PATH);
    result = roundtrip(path);
    if (result) {
        fprintf(stderr, "roundtrip failed at line %d\n", result);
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
