#include "palettes.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "verse_palettes_data.h"

static const char *const verse_code_follow_name = "跟随界面";

static int valid_ui(int value)
{
    return value >= 0 && value < VERSE_UI_COUNT;
}

static int valid_code(int value)
{
    return value >= 0 && value < VERSE_CODE_COUNT;
}

static int find_ui_id(const char *id);
static int find_code_id(const char *id);

static void copy_variant(VerseTheme *out, const VersePaletteCodeVariant *variant)
{
    out->code = variant->bg;
    out->code_ink = variant->fg;
    out->comment = variant->comment;
    out->keyword = variant->keyword;
    out->string = variant->string;
    out->number = variant->number;
    out->function = variant->function;
}

void verse_palette(VerseTheme *out, int ui, int code)
{
    if (out == NULL) {
        return;
    }
    if (!valid_ui(ui)) {
        ui = VERSE_UI_DEFAULT;
    }
    if (!valid_code(code)) {
        code = VERSE_CODE_FOLLOW;
    }

    const VersePaletteUiData *base = &verse_palette_ui[ui];
    out->chrome = base->chrome;
    out->paper = base->paper;
    out->raised = base->raised;
    out->ink = base->ink;
    out->muted = base->muted;
    out->line = base->line;
    out->accent = base->accent;
    out->quote = base->quote;
    out->code = base->code;
    out->soft = base->soft;
    out->accent_ink = base->accent_ink;
    out->accent_soft = base->accent_soft;
    out->inline_code = base->inline_code;
    out->strong = base->strong;
    out->seal = base->seal;
    out->selection = base->selection;
    out->code_ink = base->code_ink;
    out->keyword = base->keyword;
    out->string = base->string;
    out->number = base->number;
    out->comment = base->comment;
    out->function = base->function;

    if (code == VERSE_CODE_FOLLOW) {
        return;
    }
    const VersePaletteCodeData *selected = &verse_palette_code[code - 1];
    const VersePaletteCodeVariant *variant = base->dark
        ? &selected->dark : &selected->light;
    if (base->dark && !selected->has_dark && selected->has_light) {
        variant = &selected->light;
    } else if (!base->dark && !selected->has_light && selected->has_dark) {
        variant = &selected->dark;
    }
    copy_variant(out, variant);
}

const char *verse_ui_name(int ui)
{
    return valid_ui(ui) ? verse_palette_ui[ui].name : verse_palette_ui[VERSE_UI_DEFAULT].name;
}

const char *verse_code_name(int code)
{
    if (code == VERSE_CODE_FOLLOW) {
        return verse_code_follow_name;
    }
    return valid_code(code) ? verse_palette_code[code - 1].name
                            : verse_code_follow_name;
}

static bool preference_path(wchar_t *path, size_t capacity)
{
    wchar_t root[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"APPDATA", root, MAX_PATH);
    if (length == 0 || length >= sizeof(root) / sizeof(root[0])) {
        length = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
    }
    if (length == 0 || length >= sizeof(root) / sizeof(root[0])) {
        return false;
    }
    if (CreateDirectoryW(root, NULL) == 0 && GetLastError() != ERROR_ALREADY_EXISTS) {
        return false;
    }
    wchar_t directory[MAX_PATH];
    int written = _snwprintf_s(directory, sizeof(directory) / sizeof(directory[0]),
                                _TRUNCATE, L"%ls\\Aether\\Verse", root);
    if (written < 0) {
        return false;
    }
    wchar_t *separator = wcsrchr(directory, L'\\');
    if (separator != NULL) {
        *separator = L'\0';
        if (CreateDirectoryW(directory, NULL) == 0 && GetLastError() != ERROR_ALREADY_EXISTS) {
            return false;
        }
        *separator = L'\\';
    }
    if (CreateDirectoryW(directory, NULL) == 0 && GetLastError() != ERROR_ALREADY_EXISTS) {
        return false;
    }
    return _snwprintf_s(path, capacity, _TRUNCATE, L"%ls\\preferences.ini", directory) >= 0;
}

static int find_ui_id(const char *id)
{
    for (int index = 0; index < VERSE_UI_COUNT; ++index) {
        if (strcmp(id, verse_palette_ui[index].id) == 0) {
            return index;
        }
    }
    return -1;
}

static int find_code_id(const char *id)
{
    if (strcmp(id, "follow") == 0) {
        return VERSE_CODE_FOLLOW;
    }
    for (int index = 1; index < VERSE_CODE_COUNT; ++index) {
        if (strcmp(id, verse_palette_code[index - 1].id) == 0) {
            return index;
        }
    }
    return -1;
}

static void trim_line(char *line)
{
    size_t length = strlen(line);
    while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r' ||
                          line[length - 1] == ' ' || line[length - 1] == '\t')) {
        line[--length] = '\0';
    }
}

void verse_load_preferences(int *ui, int *code)
{
    if (ui == NULL || code == NULL) {
        return;
    }
    *ui = VERSE_UI_DEFAULT;
    *code = VERSE_CODE_FOLLOW;
    wchar_t path[MAX_PATH];
    if (!preference_path(path, sizeof(path) / sizeof(path[0]))) {
        return;
    }
    FILE *file = NULL;
    if (_wfopen_s(&file, path, L"rb") != 0) {
        return;
    }
    char ui_id[64];
    char code_id[64];
    bool got_ui = fgets(ui_id, sizeof(ui_id), file) != NULL;
    bool got_code = fgets(code_id, sizeof(code_id), file) != NULL;
    (void)fclose(file);
    if (!got_ui || !got_code) {
        return;
    }
    trim_line(ui_id);
    trim_line(code_id);
    int loaded_ui = find_ui_id(ui_id);
    int loaded_code = find_code_id(code_id);
    if (valid_ui(loaded_ui) && valid_code(loaded_code)) {
        *ui = loaded_ui;
        *code = loaded_code;
    }
}

bool verse_save_preferences(int ui, int code)
{
    if (!valid_ui(ui) || !valid_code(code)) {
        return false;
    }
    wchar_t path[MAX_PATH];
    if (!preference_path(path, sizeof(path) / sizeof(path[0]))) {
        return false;
    }
    wchar_t temporary[MAX_PATH];
    if (_snwprintf_s(temporary, sizeof(temporary) / sizeof(temporary[0]), _TRUNCATE,
                     L"%ls.%lu.tmp", path, GetCurrentProcessId()) < 0) {
        return false;
    }
    FILE *file = NULL;
    if (_wfopen_s(&file, temporary, L"wbx") != 0) {
        return false;
    }
    const char *id = code == VERSE_CODE_FOLLOW ? "follow" :
                     verse_palette_code[code - 1].id;
    int written = fprintf(file, "%s\n%s\n", verse_palette_ui[ui].id, id);
    if (fclose(file) != 0 || written < 0) {
        (void)DeleteFileW(temporary);
        return false;
    }
    if (!MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        (void)DeleteFileW(temporary);
        return false;
    }
    return true;
}
