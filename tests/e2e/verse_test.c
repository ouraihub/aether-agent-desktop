#include "notebook.h"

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
    CHECK(note_edit(&note, "甲替换丁", 3));
    CHECK(note_dirty(&note));
    CHECK(note_step(&note, -1));
    CHECK(!strcmp(note_text(&note), "甲乙\n\n中间\n丙丁"));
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
    CHECK(RemoveDirectoryW(dir));
    return 0;
}
