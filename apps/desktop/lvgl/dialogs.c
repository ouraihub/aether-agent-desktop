#include "shell.h"
#include <commdlg.h>
#include <process.h>
#include <shlobj.h>
#include <string.h>
#include <wchar.h>

static bool choose_path(HWND owner, AetherMarkdownStorageRequest *request)
{
    OPENFILENAMEW dialog = {0};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFile = request->operation == AETHER_MARKDOWN_RENAME ?
                       request->destination : request->path;
    dialog.nMaxFile = AETHER_MARKDOWN_PATH;
    dialog.lpstrDefExt = L"md";
    dialog.lpstrFilter = L"Markdown\0*.md;*.markdown\0";
    dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (request->operation == AETHER_MARKDOWN_LOAD) {
        dialog.Flags |= OFN_FILEMUSTEXIST;
        return GetOpenFileNameW(&dialog) != 0;
    }
    dialog.lpstrTitle = request->operation == AETHER_MARKDOWN_RENAME ? L"重命名（同一文件夹）" :
                         L"另存为新的 Markdown 文件";
    return GetSaveFileNameW(&dialog) != 0;
}

static bool choose_folder(HWND owner, wchar_t *path)
{
    BROWSEINFOW dialog = {0};
    PIDLIST_ABSOLUTE selected;
    bool result;
    dialog.hwndOwner = owner;
    dialog.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    selected = SHBrowseForFolderW(&dialog);
    if (!selected) {
        return false;
    }
    result = SHGetPathFromIDListW(selected, path) != 0;
    CoTaskMemFree(selected);
    return result;
}

static unsigned __stdcall run_request(void *data)
{
    AetherMarkdownStorageRequest *request = data;
    request->result = aether_markdown_storage_execute(request);
    return 0;
}

static void notify(VerseApp *app, AetherMarkdownStorageResult result)
{
    static const wchar_t *const messages[] = {
        L"", L"文件已变更或目标已存在。请另存为新文件。",
        L"无法访问文件，请检查路径和权限。",
        L"请选择 UTF-8 Markdown 文件，请勿混用换行格式。",
        L"超出限制：正文须小于 16 KiB，最多 64 个文件、6 个标签。"
    };
    MessageBoxW(app->window, messages[result], L"Verse", MB_ICONWARNING);
}

bool export_markdown(VerseApp *app)
{
    AetherMarkdownStorageRequest request = {0};
    wchar_t path[AETHER_MARKDOWN_PATH] = {0};
    OPENFILENAMEW dialog = {0};
    if (!app->tab || !app->tab->note) {
        return false;
    }
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = app->window;
    dialog.lpstrFile = path;
    dialog.nMaxFile = AETHER_MARKDOWN_PATH;
    dialog.lpstrDefExt = L"md";
    dialog.lpstrFilter = L"Markdown\0*.md;*.markdown\0";
    dialog.lpstrTitle = L"导出 Markdown";
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&dialog)) {
        return false;
    }
    if (!verse_application_prepare_save(&app->application, path, &request)) {
        notify(app, AETHER_MARKDOWN_LIMIT);
        return false;
    }
    request.replace = false;
    request.result = aether_markdown_storage_execute(&request);
    if (request.result != AETHER_MARKDOWN_DONE) {
        notify(app, request.result);
        return false;
    }
    return true;
}

static const wchar_t *leaf_name(const wchar_t *path)
{
    return wcsrchr(path, L'\\') + 1;
}

static int recent_index(const VerseApp *app, const wchar_t *path)
{
    int i = 0;
    while (i < app->recent_count && _wcsicmp(app->recent[i], path)) {
        ++i;
    }
    return i;
}

static void add_recent(VerseApp *app, const wchar_t *path)
{
    int i = recent_index(app, path);
    if (i == app->recent_count && app->recent_count < RECENT_COUNT) {
        ++app->recent_count;
    }
    i = LV_MIN(i, RECENT_COUNT - 1);
    if (i) {
        memmove(app->recent + 1, app->recent, (size_t)i * sizeof(app->recent[0]));
    }
    memcpy(app->recent[0], path, (wcslen(path) + 1) * sizeof(*path));
}

static bool start_request(VerseApp *app)
{
    app->worker = (HANDLE)_beginthreadex(NULL, 0, run_request, &app->request, 0, NULL);
    if (!app->worker) {
        notify(app, AETHER_MARKDOWN_IO_ERROR);
    }
    return app->worker != NULL;
}

static bool save_tab(VerseApp *app, int index, bool save_as)
{
    const AetherMarkdownDocument *note = app->tabs[index].note;
    AetherMarkdownStorageRequest *req = &app->request;
    req->operation = AETHER_MARKDOWN_SAVE;
    if (save_as) {
        req->path[0] = 0;
    } else {
        memcpy(req->path, note->path, sizeof(req->path));
    }
    if (!req->path[0] && !choose_path(app->window, req)) {
        return false;
    }
    for (int i = 0; i < app->count; ++i) {
        if ((i != index || save_as) && !_wcsicmp(req->path, app->tabs[i].note->path)) {
            notify(app, AETHER_MARKDOWN_CONFLICT);
            return false;
        }
    }
    if (!aether_markdown_document_prepare_save(note, req)) {
        notify(app, AETHER_MARKDOWN_LIMIT);
        return false;
    }
    app->request_tab = index;
    return start_request(app);
}

static void save_remaining(VerseApp *app)
{
    while (app->save_next < app->count) {
        int index = app->save_next++;
        const AetherMarkdownDocument *note = app->tabs[index].note;
        if (aether_markdown_document_dirty(note) || !note->path[0]) {
            if (!save_tab(app, index, false)) {
                app->saving_all = false;
            }
            return;
        }
    }
    app->saving_all = false;
}

static void request_rename(VerseApp *app)
{
    if (!app->tab || !app->tab->note->path[0]) {
        return;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    AetherMarkdownStorageRequest *req = &app->request;
    req->operation = AETHER_MARKDOWN_RENAME;
    memcpy(req->path, note->path, sizeof(req->path));
    memcpy(req->destination, note->path, sizeof(req->destination));
    if (!choose_path(app->window, req)) {
        return;
    }
    for (int i = 0; i < app->count; ++i) {
        if (i != app->active && !_wcsicmp(req->destination, app->tabs[i].note->path)) {
            notify(app, AETHER_MARKDOWN_CONFLICT);
            return;
        }
    }
    req->expected_count = note->disk_size;
    memcpy(req->expected, note->disk_baseline, note->disk_size);
    app->request_tab = app->active;
    start_request(app);
}

static bool allow_encoding_reload(VerseApp *app)
{
    AetherMarkdownDocument *note = app->tab->note;
    if (!aether_markdown_document_dirty(note)) {
        return true;
    }
    wchar_t title[AETHER_MARKDOWN_PATH];
    if (!MultiByteToWideChar(CP_UTF8, 0, app->tab->title, -1,
                             title, AETHER_MARKDOWN_PATH)) {
        return false;
    }
    return MessageBoxW(app->window, L"重新打开将丢弃未保存修改。\n"
        L"选择“否”返回编辑，按 Ctrl+S 保存。", title,
        MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) == IDYES;
}

static void request_open(VerseApp *app, Command command)
{
    AetherMarkdownStorageRequest *req = &app->request;
    req->path[0] = 0;
    req->operation = command == OPEN_DIR ? AETHER_MARKDOWN_LIST : AETHER_MARKDOWN_LOAD;
    req->encoding = AETHER_MARKDOWN_ENCODING_UTF8;
    app->reload_encoding = command >= ENCODING_ID &&
        command < ENCODING_ID + AETHER_MARKDOWN_ENCODING_COUNT;
    if (app->reload_encoding) {
        if (!app->tab || !app->tab->note->path[0]) {
            app->reload_encoding = false;
            return;
        }
        if ((AetherMarkdownEncoding)(command - ENCODING_ID) == app->tab->note->encoding) {
            app->reload_encoding = false;
            return;
        }
        if (!allow_encoding_reload(app)) {
            app->reload_encoding = false;
            return;
        }
        memcpy(req->path, app->tab->note->path, sizeof(req->path));
        req->encoding = (AetherMarkdownEncoding)(command - ENCODING_ID);
        app->request_tab = app->active;
    }
    if (!app->reload_encoding && command == OPEN_DIR) {
        if (!choose_folder(app->window, req->path)) {
            app->reload_encoding = false;
            return;
        }
    } else if (command == REOPEN_CLOSED) {
        if (!app->closed_path[0]) {
            return;
        }
        memcpy(req->path, app->closed_path, sizeof(req->path));
    } else if (command >= RECENT_ID && command < ENCODING_ID) {
        int i = (int)command - RECENT_ID;
        if (i >= app->recent_count) {
            return;
        }
        memcpy(req->path, app->recent[i], sizeof(req->path));
    } else if (command >= FILE_ID && command < RECENT_ID) {
        int i = (int)command - FILE_ID;
        if (i >= app->folder.count) {
            return;
        }
        const wchar_t *root = app->folder.path;
        const wchar_t *sep = root[wcslen(root) - 1] == L'\\' ? L"" : L"\\";
        if (swprintf_s(req->path, AETHER_MARKDOWN_PATH,
            L"%ls%ls%ls", root, sep, app->folder.files[i]) < 0) {
            notify(app, AETHER_MARKDOWN_LIMIT);
            return;
        }
    }
    if (!req->path[0] && !choose_path(app->window, req)) {
        app->reload_encoding = false;
        return;
    }
    if (req->operation == AETHER_MARKDOWN_LOAD && !app->reload_encoding) {
        for (int i = 0; i < app->count; ++i) {
            if (!_wcsicmp(req->path, app->tabs[i].note->path)) {
                add_recent(app, req->path);
                if (!_wcsicmp(app->closed_path, req->path)) {
                    app->closed_path[0] = 0;
                }
                app->active = i;
                app->tab = &app->tabs[i];
                app->refresh = true;
                return;
            }
        }
        if (app->count == TAB_COUNT) {
            notify(app, AETHER_MARKDOWN_LIMIT);
            return;
        }
    }
    if (!start_request(app)) {
        app->reload_encoding = false;
    }
}

void handle_files(VerseApp *app, Command command)
{
    switch (command) {
        case QUICK_OPEN:
            command = quick_picker(app);
            if (command != NONE) {
                request_open(app, command);
            }
            break;
        case SAVE_FILE: case SAVE_AS:
            if (app->tab) {
                save_tab(app, app->active, command == SAVE_AS);
            }
            break;
        case SAVE_ALL:
            app->save_next = 0;
            app->saving_all = true;
            save_remaining(app);
            break;
        case RENAME_FILE: request_rename(app); break;
        case REVEAL_FILE: case COPY_PATH: case FILE_PROPERTIES:
            show_file_details(app, command);
            break;
        default: request_open(app, command); break;
    }
}

static void complete_rename(VerseApp *app, const AetherMarkdownStorageRequest *req)
{
    int index = recent_index(app, req->path);
    if (index < app->recent_count) {
        --app->recent_count;
        memmove(app->recent + index, app->recent + index + 1,
                (size_t)(app->recent_count - index) * sizeof(app->recent[0]));
    }
    if (!_wcsicmp(app->closed_path, req->path)) {
        memcpy(app->closed_path, req->destination, sizeof(app->closed_path));
    }
    size_t prefix = (size_t)(leaf_name(req->path) - req->path);
    size_t root = wcslen(app->folder.path);
    if ((prefix == root || prefix == root + 1) &&
        !_wcsnicmp(req->path, app->folder.path, root)) {
        for (int i = 0; i < app->folder.count; ++i) {
            if (!_wcsicmp(app->folder.files[i], leaf_name(req->path))) {
                const wchar_t *name = leaf_name(req->destination);
                memcpy(app->folder.files[i], name, (wcslen(name) + 1) * sizeof(*name));
                break;
            }
        }
    }
}

void complete_files(VerseApp *app)
{
    if (WaitForSingleObject(app->worker, 0) != WAIT_OBJECT_0) {
        return;
    }
    CloseHandle(app->worker);
    app->worker = NULL;
    AetherMarkdownStorageRequest *req = &app->request;
    if (req->result != AETHER_MARKDOWN_DONE) {
        app->saving_all = false;
        app->reload_encoding = false;
        notify(app, req->result);
        return;
    }
    if (req->operation == AETHER_MARKDOWN_LIST) {
        app->folder.count = req->count;
        memcpy(app->folder.path, req->path, sizeof(req->path));
        memcpy(app->folder.files, req->files,
               (size_t)req->count * sizeof(req->files[0]));
        app->sidebar = true;
    } else if (req->operation == AETHER_MARKDOWN_LOAD) {
        bool replacing = app->reload_encoding;
        if (replacing) {
            if (!verse_application_replace_open_result(
                    &app->application, app->request_tab, req)) {
                app->reload_encoding = false;
                app->saving_all = false;
                notify(app, AETHER_MARKDOWN_INVALID_TEXT);
                return;
            }
            app->tab = &app->tabs[app->request_tab];
            draft_discard(app, app->tab);
            app->tab->note = &app->application.documents[app->request_tab].markdown;
            app->active = app->request_tab;
            app->tab->mode = SOURCE_MODE;
        } else if (!verse_application_open_result(&app->application, req)) {
            app->saving_all = false;
            notify(app, AETHER_MARKDOWN_LIMIT);
            return;
        }
        if (!replacing) {
            app->active = app->count++;
            app->tab = &app->tabs[app->active];
            app->tab->note = &app->application.documents[app->active].markdown;
            app->tab->mode = SOURCE_MODE;
        }
        app->reload_encoding = false;
        if (!_wcsicmp(app->closed_path, req->path)) {
            app->closed_path[0] = 0;
        }
        add_recent(app, app->tab->note->path);
        if (!WideCharToMultiByte(CP_UTF8, 0, leaf_name(app->tab->note->path),
                                 -1, app->tab->title,
                                 sizeof(app->tab->title), NULL, NULL)) {
            notify(app, AETHER_MARKDOWN_INVALID_TEXT);
        }
    } else {
        Tab *tab = &app->tabs[app->request_tab];
        AetherMarkdownStorageResult result =
            req->operation == AETHER_MARKDOWN_SAVE
                ? (verse_application_finish_save(&app->application, req)
                       ? AETHER_MARKDOWN_DONE : AETHER_MARKDOWN_IO_ERROR)
                : aether_markdown_document_finish_storage(tab->note, req);
        if (result != AETHER_MARKDOWN_DONE) {
            app->saving_all = false;
            notify(app, result);
            return;
        }
        if (req->operation == AETHER_MARKDOWN_RENAME) {
            complete_rename(app, req);
        }
        add_recent(app, tab->note->path);
        if (!WideCharToMultiByte(CP_UTF8, 0, leaf_name(tab->note->path), -1,
                                 tab->title, sizeof(tab->title), NULL, NULL)) {
            notify(app, AETHER_MARKDOWN_INVALID_TEXT);
        }
    }
    app->refresh = true;
    if (app->saving_all) {
        save_remaining(app);
    }
}
