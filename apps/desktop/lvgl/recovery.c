#include "recovery.h"

#include <windows.h>
#include <string.h>
#include <wchar.h>

/* Windows little-endian format, no struct padding or string terminators:
 * magic/version, kind, id, cursor, UTF-16 identity units, UTF-8 bytes,
 * checksum, then identity (path OR untitled key) and text. */
#define HEADER 32u
#define MAX_RECORD (HEADER + (AETHER_MARKDOWN_PATH - 1u) * sizeof(wchar_t) + \
                   AETHER_MARKDOWN_BYTES - 1u)
#define SCAN_LIMIT 256u

static uint64_t last_id;

static bool local_path(const wchar_t *path)
{
    return ((path[0] >= L'A' && path[0] <= L'Z') ||
            (path[0] >= L'a' && path[0] <= L'z')) &&
           path[1] == L':' && path[2] == L'\\' && !wcschr(path + 2, L':');
}

static RecoveryResult missing_or_error(void)
{
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
        ? RECOVERY_NOT_FOUND : RECOVERY_IO_ERROR;
}

/* Only create our own directories. A partial first run can be resumed. */
static RecoveryResult directory(wchar_t *root, bool create)
{
    static const wchar_t *const parts[] = {L"\\Aether", L"\\Verse", L"\\recovery"};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", root, AETHER_MARKDOWN_PATH);
    if (n >= AETHER_MARKDOWN_PATH) {
        return RECOVERY_LIMIT;
    }
    if (!n || !local_path(root)) {
        return RECOVERY_IO_ERROR;
    }
    if (root[n - 1] == L'\\') {
        root[--n] = 0;
    }
    for (size_t i = 0; i < _countof(parts); ++i) {
        size_t length = wcslen(parts[i]);
        if (n + length >= AETHER_MARKDOWN_PATH) {
            return RECOVERY_LIMIT;
        }
        memcpy(root + n, parts[i], (length + 1) * sizeof(wchar_t));
        n += (DWORD)length;
        if (create && !CreateDirectoryW(root, NULL) &&
            GetLastError() != ERROR_ALREADY_EXISTS) {
            return RECOVERY_IO_ERROR;
        }
        DWORD attributes = GetFileAttributesW(root);
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            return create ? RECOVERY_IO_ERROR : missing_or_error();
        }
        if (!(attributes & FILE_ATTRIBUTE_DIRECTORY) ||
            (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
            return RECOVERY_IO_ERROR;
        }
    }
    return RECOVERY_DONE;
}

static RecoveryResult identity(const wchar_t *path, const wchar_t *key,
                               const wchar_t **name, size_t *units)
{
    if (!path) {
        return RECOVERY_INVALID;
    }
    *name = *path ? path : key;
    if (!*name || !**name) {
        return RECOVERY_INVALID;
    }
    *units = wcsnlen(*name, AETHER_MARKDOWN_PATH);
    if (*units == AETHER_MARKDOWN_PATH) {
        return RECOVERY_LIMIT;
    }
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, *name, (int)*units,
                             NULL, 0, NULL, NULL)) {
        return RECOVERY_INVALID;
    }
    if (*path) {
        const wchar_t *ext = wcsrchr(path, L'.');
        if (!local_path(path) || !ext ||
            (_wcsicmp(ext, L".md") && _wcsicmp(ext, L".markdown"))) {
            return RECOVERY_INVALID;
        }
    }
    return RECOVERY_DONE;
}

/* FNV-1a over the exact UTF-16 identity. The digest is only a locator;
 * reads also check the stored name and never use it as a filesystem path. */
static void leaf_name(wchar_t *leaf, bool untitled, const wchar_t *name, size_t units)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    const unsigned char *bytes = (const unsigned char *)name;
    for (size_t i = 0; i < units * sizeof(wchar_t); ++i) {
        hash = (hash ^ bytes[i]) * UINT64_C(1099511628211);
    }
    swprintf_s(leaf, AETHER_MARKDOWN_PATH, L"%lc-%016llx.rec", untitled ? L'u' : L'p',
               (unsigned long long)hash);
}

static RecoveryResult resolve(const wchar_t *path, const wchar_t *key, bool create,
                              wchar_t *file, const wchar_t **name, size_t *units)
{
    RecoveryResult result = identity(path, key, name, units);
    if (result != RECOVERY_DONE) {
        return result;
    }
    wchar_t root[AETHER_MARKDOWN_PATH], leaf[AETHER_MARKDOWN_PATH];
    result = directory(root, create);
    if (result != RECOVERY_DONE) {
        return result;
    }
    leaf_name(leaf, !*path, *name, *units);
    return _snwprintf_s(file, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls\\%ls", root, leaf) < 0
        ? RECOVERY_LIMIT : RECOVERY_DONE;
}

static bool valid_text(const char *text, size_t bytes, int32_t cursor)
{
    return cursor >= 0 && !memchr(text, '\r', bytes) && !memchr(text, 0, bytes) &&
           (!bytes || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text,
                                          (int)bytes, NULL, 0) > 0) &&
           cursor <= aether_markdown_document_length(text);
}

/* Detect accidental corruption, including changes that still form UTF-8. */
static uint32_t checksum(const unsigned char *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) {
        if (i < 28 || i >= HEADER) {
            hash = (hash ^ data[i]) * 16777619u;
        }
    }
    return hash;
}

static RecoveryResult decode(const unsigned char *data, DWORD size, RecoveryRecord *out)
{
    if (size < HEADER || memcmp(data, "IKR1", 4)) {
        return RECOVERY_INVALID;
    }
    uint32_t kind, units, bytes, stored;
    memcpy(&kind, data + 4, 4);
    memcpy(&out->id, data + 8, 8);
    memcpy(&out->cursor, data + 16, 4);
    memcpy(&units, data + 20, 4);
    memcpy(&bytes, data + 24, 4);
    memcpy(&stored, data + 28, 4);
    if (kind > 1 || !out->id || out->id == UINT64_MAX || !units || units >= AETHER_MARKDOWN_PATH ||
        bytes >= AETHER_MARKDOWN_BYTES || HEADER + units * sizeof(wchar_t) + bytes != size ||
        stored != checksum(data, size)) {
        return RECOVERY_INVALID;
    }
    wchar_t *name = kind ? out->key : out->path;
    memcpy(name, data + HEADER, units * sizeof(wchar_t));
    name[units] = 0;
    const wchar_t *checked;
    size_t length;
    if (identity(out->path, out->key, &checked, &length) != RECOVERY_DONE ||
        length != units || checked != name) {
        return RECOVERY_INVALID;
    }
    memcpy(out->text, data + HEADER + units * sizeof(wchar_t), bytes);
    out->text[bytes] = 0;
    return valid_text(out->text, bytes, out->cursor) ? RECOVERY_DONE : RECOVERY_INVALID;
}

static RecoveryResult read_file(const wchar_t *file, RecoveryRecord *out)
{
    HANDLE handle = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL,
                                OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (handle == INVALID_HANDLE_VALUE) {
        return missing_or_error();
    }
    BY_HANDLE_FILE_INFORMATION info = {0};
    unsigned char data[MAX_RECORD];
    DWORD count = 0;
    RecoveryResult result = RECOVERY_IO_ERROR;
    if (GetFileType(handle) == FILE_TYPE_DISK && GetFileInformationByHandle(handle, &info) &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) {
        if (info.nFileSizeHigh || info.nFileSizeLow > sizeof(data)) {
            result = RECOVERY_LIMIT;
        } else if (ReadFile(handle, data, info.nFileSizeLow, &count, NULL) &&
                   count == info.nFileSizeLow) {
            result = decode(data, count, out);
        }
    }
    return CloseHandle(handle) ? result : RECOVERY_IO_ERROR;
}

static RecoveryResult read_matching(const wchar_t *file, const wchar_t *path,
                                    const wchar_t *key, RecoveryRecord *out)
{
    RecoveryRecord record = {0};
    RecoveryResult result = read_file(file, &record);
    if (result != RECOVERY_DONE) {
        return result;
    }
    if (wcscmp(record.path, path) || (!*path && wcscmp(record.key, key))) {
        return RECOVERY_INVALID;
    }
    if (record.id > last_id) {
        last_id = record.id;
    }
    if (out) {
        *out = record;
    }
    return RECOVERY_DONE;
}

static RecoveryResult publish(const wchar_t *file, const unsigned char *data, DWORD size)
{
    wchar_t temp[AETHER_MARKDOWN_PATH];
    if (_snwprintf_s(temp, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls.%016llx.tmp", file,
                     (unsigned long long)last_id) < 0) {
        return RECOVERY_LIMIT;
    }
    HANDLE handle = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    if (handle == INVALID_HANDLE_VALUE) {
        return RECOVERY_IO_ERROR;
    }
    DWORD written = 0;
    bool ok = WriteFile(handle, data, size, &written, NULL) && written == size &&
              FlushFileBuffers(handle);
    if (CloseHandle(handle) && ok && MoveFileExW(temp, file, MOVEFILE_REPLACE_EXISTING |
                                                MOVEFILE_WRITE_THROUGH)) {
        return RECOVERY_DONE;
    }
    DeleteFileW(temp);
    return RECOVERY_IO_ERROR;
}

RecoveryResult recovery_write(const wchar_t *path, const wchar_t *key,
                              const char *text, int32_t cursor)
{
    if (!text) {
        return RECOVERY_INVALID;
    }
    size_t length = strnlen(text, AETHER_MARKDOWN_BYTES);
    if (length == AETHER_MARKDOWN_BYTES) {
        return RECOVERY_LIMIT;
    }
    if (!valid_text(text, length, cursor)) {
        return RECOVERY_INVALID;
    }
    wchar_t file[AETHER_MARKDOWN_PATH];
    const wchar_t *name;
    size_t units;
    RecoveryResult result = resolve(path, key, true, file, &name, &units);
    if (result != RECOVERY_DONE) {
        return result;
    }
    result = read_matching(file, path, key, NULL);
    if (result != RECOVERY_DONE && result != RECOVERY_NOT_FOUND) {
        return result;
    }
    /* Maintain strict order even across rapid saves or a clock adjustment. */
    FILETIME now;
    GetSystemTimePreciseAsFileTime(&now);
    uint64_t ticks = ((uint64_t)now.dwHighDateTime << 32) | now.dwLowDateTime;
    if (last_id >= UINT64_MAX - 1) {
        return RECOVERY_LIMIT;
    }
    last_id = ticks > last_id ? ticks : last_id + 1;
    unsigned char data[MAX_RECORD];
    uint32_t kind = *path ? 0u : 1u;
    uint32_t count = (uint32_t)units, bytes = (uint32_t)length;
    memcpy(data, "IKR1", 4);
    memcpy(data + 4, &kind, 4);
    memcpy(data + 8, &last_id, 8);
    memcpy(data + 16, &cursor, 4);
    memcpy(data + 20, &count, 4);
    memcpy(data + 24, &bytes, 4);
    memcpy(data + HEADER, name, units * sizeof(wchar_t));
    memcpy(data + HEADER + units * sizeof(wchar_t), text, length);
    DWORD size = (DWORD)(HEADER + units * sizeof(wchar_t) + length);
    uint32_t hash = checksum(data, size);
    memcpy(data + 28, &hash, 4);
    return publish(file, data, size);
}

RecoveryResult recovery_read(const wchar_t *path, const wchar_t *key, RecoveryRecord *out)
{
    if (!out) {
        return RECOVERY_INVALID;
    }
    wchar_t file[AETHER_MARKDOWN_PATH];
    const wchar_t *name;
    size_t units;
    RecoveryResult result = resolve(path, key, false, file, &name, &units);
    return result == RECOVERY_DONE ? read_matching(file, path, key, out) : result;
}

RecoveryResult recovery_remove(const wchar_t *path, const wchar_t *key)
{
    wchar_t file[AETHER_MARKDOWN_PATH];
    const wchar_t *name;
    size_t units;
    RecoveryResult result = resolve(path, key, false, file, &name, &units);
    if (result != RECOVERY_DONE) {
        return result;
    }
    result = read_matching(file, path, key, NULL);
    if (result != RECOVERY_DONE) {
        return result;
    }
    return DeleteFileW(file) ? RECOVERY_DONE : missing_or_error();
}

RecoveryResult recovery_next(uint64_t after_id, RecoveryRecord *out)
{
    if (!out) {
        return RECOVERY_INVALID;
    }
    wchar_t root[AETHER_MARKDOWN_PATH], file[AETHER_MARKDOWN_PATH];
    RecoveryResult result = directory(root, false);
    if (result != RECOVERY_DONE) {
        return result;
    }
    if (_snwprintf_s(file, AETHER_MARKDOWN_PATH, _TRUNCATE, L"%ls\\u-*.rec", root) < 0) {
        return RECOVERY_LIMIT;
    }
    WIN32_FIND_DATAW entry;
    HANDLE search = FindFirstFileW(file, &entry);
    if (search == INVALID_HANDLE_VALUE) {
        return missing_or_error();
    }
    unsigned scanned = 0;
    RecoveryRecord best = {0};
    do {
        if (++scanned > SCAN_LIMIT) {
            result = RECOVERY_LIMIT;
            break;
        }
        if ((entry.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            _snwprintf_s(file, AETHER_MARKDOWN_PATH, _TRUNCATE,
                         L"%ls\\%ls", root, entry.cFileName) < 0) {
            continue;
        }
        RecoveryRecord current = {0};
        if (read_file(file, &current) != RECOVERY_DONE || !current.key[0]) {
            continue;
        }
        wchar_t leaf[AETHER_MARKDOWN_PATH];
        leaf_name(leaf, true, current.key, wcslen(current.key));
        if (wcscmp(leaf, entry.cFileName)) {
            continue;
        }
        if (current.id > last_id) {
            last_id = current.id;
        }
        if (current.id > after_id && (!best.id || current.id < best.id)) {
            best = current;
        }
    } while (FindNextFileW(search, &entry));
    if (result == RECOVERY_DONE && GetLastError() != ERROR_NO_MORE_FILES) {
        result = RECOVERY_IO_ERROR;
    }
    if (!FindClose(search)) {
        return RECOVERY_IO_ERROR;
    }
    if (result != RECOVERY_DONE || !best.id) {
        return result == RECOVERY_DONE ? RECOVERY_NOT_FOUND : result;
    }
    *out = best;
    return RECOVERY_DONE;
}
