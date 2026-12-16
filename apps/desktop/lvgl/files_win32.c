#include "notebook.h"

#include <windows.h>
#include <wchar.h>
#include <string.h>

/* Only local Markdown paths selected in the application. Refuse alternate
 * streams and redirected leaf entries. This is not a filesystem sandbox. */
static bool markdown(const wchar_t *path)
{
    const wchar_t *ext = wcsrchr(path, L'.');
    return ext && (!_wcsicmp(ext, L".md") || !_wcsicmp(ext, L".markdown"));
}

static NoteResult read_file(const wchar_t *path, char *out)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return IO_ERROR;
    }
    BY_HANDLE_FILE_INFORMATION info = {0};
    DWORD count = 0;
    bool ok = GetFileType(file) == FILE_TYPE_DISK &&
              GetFileInformationByHandle(file, &info) &&
              !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
              ReadFile(file, out, NOTE_BYTES, &count, NULL);
    if (!CloseHandle(file) || !ok) {
        return IO_ERROR;
    }
    if (count == NOTE_BYTES || info.nFileSizeHigh || info.nFileSizeLow != count) {
        return LIMIT;
    }
    out[count] = 0;
    if (memchr(out, 0, count) || !MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, out, -1, NULL, 0)) {
        return INVALID_TEXT;
    }
    /* Never quietly normalize mixed line endings while editing. */
    bool crlf = strstr(out, "\r\n") != NULL;
    for (size_t i = 0; i < count; ++i) {
        if ((out[i] == '\r' && out[i + 1] != '\n') ||
            (crlf && out[i] == '\n' && (!i || out[i - 1] != '\r'))) {
            return INVALID_TEXT;
        }
    }
    return DONE;
}

static NoteResult publish(NoteRequest *request)
{
    wchar_t temp[NOTE_PATH];
    int n = swprintf_s(temp, NOTE_PATH, L"%ls.%lu.tmp", request->path,
                       GetCurrentProcessId());
    if (n < 0) {
        return LIMIT;
    }
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return IO_ERROR;
    }
    DWORD size = (DWORD)strlen(request->bytes);
    DWORD written = 0;
    bool ok = WriteFile(file, request->bytes, size, &written, NULL) &&
              written == size && FlushFileBuffers(file);
    NoteResult result = IO_ERROR;
    if (CloseHandle(file) && ok) {
        if (request->replace) {
            char current[NOTE_BYTES];
            if (read_file(request->path, current) != DONE ||
                strcmp(current, request->expected)) {
                result = CONFLICT;
            } else if (ReplaceFileW(request->path, temp, NULL, 0, NULL, NULL)) {
                return DONE;
            }
        } else if (MoveFileExW(temp, request->path, MOVEFILE_WRITE_THROUGH)) {
            return DONE;
        } else if (GetLastError() == ERROR_ALREADY_EXISTS ||
                   GetLastError() == ERROR_FILE_EXISTS) {
            result = CONFLICT;
        }
    }
    return DeleteFileW(temp) ? result : IO_ERROR;
}

static NoteResult list_files(NoteRequest *request)
{
    wchar_t pattern[NOTE_PATH];
    DWORD attr = GetFileAttributesW(request->path);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) {
        return IO_ERROR;
    }
    if (swprintf_s(pattern, NOTE_PATH, L"%ls\\*", request->path) < 0) {
        return LIMIT;
    }
    WIN32_FIND_DATAW data;
    HANDLE search = FindFirstFileW(pattern, &data);
    request->count = 0;
    if (search == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND ? DONE : IO_ERROR;
    }
    NoteResult result = DONE;
    do {
        if (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY |
                                     FILE_ATTRIBUTE_REPARSE_POINT) ||
            !markdown(data.cFileName)) {
            continue;
        }
        if (request->count >= NOTE_FILES ||
            wcslen(data.cFileName) + wcslen(request->path) + 2 > NOTE_PATH) {
            result = LIMIT;
            break;
        }
        memcpy(request->files[request->count++], data.cFileName,
               (wcslen(data.cFileName) + 1) * sizeof(wchar_t));
    } while (FindNextFileW(search, &data));
    if (result == DONE && GetLastError() != ERROR_NO_MORE_FILES) {
        result = IO_ERROR;
    }
    return FindClose(search) ? result : IO_ERROR;
}

void note_execute(NoteRequest *request)
{
    const wchar_t *path = request->path;
    if (!path[0] || path[1] != ':' || path[2] != '\\' ||
        wcschr(path + 2, ':') || wcslen(path) > NOTE_PATH - 18) {
        request->result = LIMIT;
    } else if (request->operation == LIST) {
        request->result = list_files(request);
    } else if (!markdown(path)) {
        request->result = INVALID_TEXT;
    } else if (request->operation == LOAD) {
        request->result = read_file(path, request->bytes);
    } else {
        request->result = publish(request);
    }
}
