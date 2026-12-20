#include "aether/markdown/storage.h"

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

static AetherMarkdownStorageResult read_raw(HANDLE file, unsigned char *out,
                                             size_t *size)
{
    BY_HANDLE_FILE_INFORMATION info = {0};
    DWORD count = 0;
    bool ok = GetFileType(file) == FILE_TYPE_DISK &&
              GetFileInformationByHandle(file, &info) &&
              !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
              ReadFile(file, out, AETHER_MARKDOWN_DISK_BYTES, &count, NULL);
    if (!ok) return AETHER_MARKDOWN_IO_ERROR;
    if (count == AETHER_MARKDOWN_DISK_BYTES || info.nFileSizeHigh ||
        info.nFileSizeLow != count) return AETHER_MARKDOWN_LIMIT;
    *size = count;
    return AETHER_MARKDOWN_DONE;
}

static size_t expected_size(const AetherMarkdownStorageRequest *request)
{
    return request->expected_count ? request->expected_count :
        strlen((const char *)request->expected);
}

static AetherMarkdownStorageResult list_folder(AetherMarkdownStorageRequest *request)
{
    wchar_t pattern[AETHER_MARKDOWN_PATH];
    DWORD attributes = GetFileAttributesW(request->path);
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        return AETHER_MARKDOWN_IO_ERROR;
    }
    if (swprintf_s(pattern, AETHER_MARKDOWN_PATH, L"%ls\\*", request->path) < 0) {
        return AETHER_MARKDOWN_LIMIT;
    }
    WIN32_FIND_DATAW entry;
    HANDLE search = FindFirstFileW(pattern, &entry);
    request->count = 0;
    if (search == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND ? AETHER_MARKDOWN_DONE :
            AETHER_MARKDOWN_IO_ERROR;
    }
    AetherMarkdownStorageResult result = AETHER_MARKDOWN_DONE;
    do {
        const wchar_t *extension = wcsrchr(entry.cFileName, L'.');
        bool is_markdown = extension &&
            (!_wcsicmp(extension, L".md") || !_wcsicmp(extension, L".markdown"));
        if ((entry.dwFileAttributes &
             (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            !is_markdown) {
            continue;
        }
        if (request->count >= AETHER_MARKDOWN_FILES ||
            wcslen(entry.cFileName) + wcslen(request->path) + 2 >
                AETHER_MARKDOWN_PATH) {
            result = AETHER_MARKDOWN_LIMIT;
            break;
        }
        memcpy(request->files[request->count++], entry.cFileName,
               (wcslen(entry.cFileName) + 1) * sizeof(wchar_t));
    } while (FindNextFileW(search, &entry));
    if (result == AETHER_MARKDOWN_DONE && GetLastError() != ERROR_NO_MORE_FILES) {
        result = AETHER_MARKDOWN_IO_ERROR;
    }
    return FindClose(search) ? result : AETHER_MARKDOWN_IO_ERROR;
}
static AetherMarkdownStorageResult read_raw_file(const wchar_t *path,
                                                  unsigned char *out,
                                                  size_t *size)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE) return AETHER_MARKDOWN_IO_ERROR;
    AetherMarkdownStorageResult result = read_raw(file, out, size);
    return CloseHandle(file) ? result : AETHER_MARKDOWN_IO_ERROR;
}

static AetherMarkdownStorageResult rename_file(const AetherMarkdownStorageRequest *request)
{
    const wchar_t *dest = request->destination;
    const wchar_t *leaf = wcsrchr(dest, L'\\');
    const wchar_t *old = wcsrchr(request->path, L'\\');
    size_t units = wcslen(dest);
    if (!leaf || units > AETHER_MARKDOWN_PATH - 18 || leaf - dest != old - request->path ||
        _wcsnicmp(dest, request->path, (size_t)(leaf - dest + 1)) ||
        wcspbrk(leaf + 1, L":/<>\"|?*") || !markdown(leaf + 1)) {
        return AETHER_MARKDOWN_INVALID_TEXT;
    }
    HANDLE file = CreateFileW(request->path, GENERIC_READ | DELETE, FILE_SHARE_READ,
                              NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return AETHER_MARKDOWN_IO_ERROR;
    }
    unsigned char current[AETHER_MARKDOWN_DISK_BYTES];
    size_t current_size = 0;
    AetherMarkdownStorageResult result = read_raw(file, current, &current_size);
    size_t expected = expected_size(request);
    if (result == AETHER_MARKDOWN_DONE &&
        (current_size != expected || memcmp(current, request->expected, expected))) {
        result = AETHER_MARKDOWN_CONFLICT;
    }
    if (result == AETHER_MARKDOWN_DONE && wcscmp(request->path, dest)) {
        union {
            FILE_RENAME_INFO align;
            unsigned char data[sizeof(FILE_RENAME_INFO) + AETHER_MARKDOWN_PATH * sizeof(wchar_t)];
        } buffer = {0};
        FILE_RENAME_INFO *info = &buffer.align;
        DWORD bytes = (DWORD)(units * sizeof(wchar_t));
        info->FileNameLength = bytes;
        memcpy(buffer.data + offsetof(FILE_RENAME_INFO, FileName), dest, bytes);
        if (!SetFileInformationByHandle(file, FileRenameInfo, info,
                                        (DWORD)(sizeof(*info) + bytes))) {
            DWORD error = GetLastError();
            result = error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS
                ? AETHER_MARKDOWN_CONFLICT : AETHER_MARKDOWN_IO_ERROR;
        }
    }
    return CloseHandle(file) ? result : AETHER_MARKDOWN_IO_ERROR;
}

static AetherMarkdownStorageResult publish(AetherMarkdownStorageRequest *request)
{
    wchar_t temp[AETHER_MARKDOWN_PATH];
    int n = swprintf_s(temp, AETHER_MARKDOWN_PATH, L"%ls.%lu.tmp", request->path,
                       GetCurrentProcessId());
    if (n < 0) {
        return AETHER_MARKDOWN_LIMIT;
    }
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return AETHER_MARKDOWN_IO_ERROR;
    }
    DWORD size = (DWORD)request->byte_count;
    DWORD written = 0;
    bool ok = WriteFile(file, request->bytes, size, &written, NULL) &&
              written == size && FlushFileBuffers(file);
    AetherMarkdownStorageResult result = AETHER_MARKDOWN_IO_ERROR;
    if (CloseHandle(file) && ok) {
        if (request->replace) {
            unsigned char current[AETHER_MARKDOWN_DISK_BYTES];
            size_t current_size = 0;
            AetherMarkdownStorageResult read_result = read_raw_file(
                request->path, current, &current_size);
            if (read_result != AETHER_MARKDOWN_DONE) {
                result = read_result;
            } else {
                size_t expected = expected_size(request);
                if (current_size != expected ||
                    memcmp(current, request->expected, expected)) {
                    result = AETHER_MARKDOWN_CONFLICT;
                } else if (ReplaceFileW(request->path, temp, NULL, 0, NULL, NULL)) {
                    return AETHER_MARKDOWN_DONE;
                }
            }
        } else if (MoveFileExW(temp, request->path, MOVEFILE_WRITE_THROUGH)) {
            return AETHER_MARKDOWN_DONE;
        } else if (GetLastError() == ERROR_ALREADY_EXISTS ||
                   GetLastError() == ERROR_FILE_EXISTS) {
            result = AETHER_MARKDOWN_CONFLICT;
        }
    }
    return DeleteFileW(temp) ? result : AETHER_MARKDOWN_IO_ERROR;
}

AetherMarkdownStorageResult aether_markdown_storage_execute(
    AetherMarkdownStorageRequest *request)
{
    const wchar_t *path = request->path;
    AetherMarkdownStorageResult result;
    if (!path[0] || path[1] != ':' || path[2] != L'\\' ||
        wcschr(path + 2, L':') || wcslen(path) > AETHER_MARKDOWN_PATH - 18) {
        result = AETHER_MARKDOWN_LIMIT;
    } else if (request->operation == AETHER_MARKDOWN_LIST) {
        result = list_folder(request);
    } else if (!markdown(path)) {
        result = AETHER_MARKDOWN_INVALID_TEXT;
    } else if (request->operation == AETHER_MARKDOWN_LOAD) {
        result = read_raw_file(path, (unsigned char *)request->bytes,
                               &request->byte_count);
        if (result == AETHER_MARKDOWN_DONE) {
            result = aether_markdown_decode((const unsigned char *)request->bytes,
                request->byte_count, request->encoding, request->text,
                &request->encoding,
                &request->crlf, &request->bom);
        }
    } else if (request->operation == AETHER_MARKDOWN_RENAME) {
        result = rename_file(request);
    } else {
        result = aether_markdown_encode(request->text, request->encoding,
            request->crlf, request->bom, request->bytes,
            sizeof(request->bytes), &request->byte_count);
        if (result == AETHER_MARKDOWN_DONE) result = publish(request);
    }
    request->result = result;
    return result;
}
