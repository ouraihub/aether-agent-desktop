#include "shell.h"
#include <commdlg.h>
#include <process.h>
#include <shlobj.h>
#include <wchar.h>

static bool choose_path(HWND owner, NoteRequest *request)
{
    if (request->operation == LIST) {
        BROWSEINFOW browse = {0};
        browse.hwndOwner = owner;
        browse.lpszTitle = L"打开 Markdown 文件夹";
        browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE item = SHBrowseForFolderW(&browse);
        bool ok = item && SHGetPathFromIDListW(item, request->path);
        CoTaskMemFree(item);
        return ok;
    }
    OPENFILENAMEW dialog = {0};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFile = request->path;
    dialog.nMaxFile = NOTE_PATH;
    dialog.lpstrDefExt = L"md";
    dialog.lpstrFilter = L"Markdown\0*.md;*.markdown\0";
    dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (request->operation == LOAD) {
        dialog.Flags |= OFN_FILEMUSTEXIST;
        return GetOpenFileNameW(&dialog) != 0;
    }
    dialog.lpstrTitle = L"另存为新的 Markdown 文件";
    return GetSaveFileNameW(&dialog) != 0;
}

static unsigned __stdcall run_request(void *data)
{
    note_execute(data);
    return 0;
}

static void notify(VerseApp *app, NoteResult result)
{
    static const wchar_t *const messages[] = {
        L"", L"文件已变更或目标已存在。请另存为新文件。",
        L"无法访问文件，请检查路径和权限。",
        L"请选择 UTF-8 Markdown 文件，请勿混用换行格式。",
        L"超出限制：正文须小于 16 KiB，最多 64 个文件、6 个标签。"
    };
    MessageBoxW(app->window, messages[result], L"Verse", MB_ICONWARNING);
}

void handle_files(VerseApp *app, Command command)
{
    NoteRequest *req = &app->request;
    req->path[0] = 0;
    req->operation = LOAD;
    if (command >= FILE_ID) {
        int i = (int)command - FILE_ID;
        if (i >= app->folder.count || swprintf_s(req->path, NOTE_PATH,
            L"%ls\\%ls", app->folder.path, app->folder.files[i]) < 0) {
            notify(app, LIMIT);
            return;
        }
    } else if (command == OPEN_DIR) {
        req->operation = LIST;
    } else if (command == SAVE_FILE || command == SAVE_AS) {
        if (!app->tab) {
            return;
        }
        req->operation = SAVE;
        if (command == SAVE_FILE) {
            memcpy(req->path, app->tab->note.path, sizeof(req->path));
        }
    }
    if (!req->path[0] && !choose_path(app->window, req)) {
        return;
    }
    if (req->operation == LOAD) {
        for (int i = 0; i < app->count; ++i) {
            if (!_wcsicmp(req->path, app->tabs[i].note.path)) {
                app->active = i;
                app->tab = &app->tabs[i];
                app->refresh = true;
                return;
            }
        }
        if (app->count == TAB_COUNT) {
            notify(app, LIMIT);
            return;
        }
    } else if (req->operation == SAVE && !note_prepare(&app->tab->note, req)) {
        notify(app, LIMIT);
        return;
    }
    app->worker = (HANDLE)_beginthreadex(NULL, 0, run_request, req, 0, NULL);
    if (!app->worker) {
        notify(app, IO_ERROR);
    }
}

void complete_files(VerseApp *app)
{
    if (WaitForSingleObject(app->worker, 0) != WAIT_OBJECT_0) {
        return;
    }
    CloseHandle(app->worker);
    app->worker = NULL;
    NoteRequest *req = &app->request;
    if (req->result != DONE) {
        notify(app, req->result);
        return;
    }
    if (req->operation == LIST) {
        app->folder.count = req->count;
        memcpy(app->folder.path, req->path, sizeof(req->path));
        memcpy(app->folder.files, req->files, (size_t)req->count * sizeof(req->files[0]));
        app->sidebar = true;
    } else {
        int i = req->operation == LOAD ? app->count : app->active;
        Tab *tab = &app->tabs[i];
        NoteResult result = note_finish(&tab->note, req);
        if (result != DONE) {
            notify(app, result);
            return;
        }
        const wchar_t *name = wcsrchr(req->path, L'\\');
        if (!WideCharToMultiByte(CP_UTF8, 0, name + 1, -1, tab->title,
                                 sizeof(tab->title), NULL, NULL)) {
            notify(app, INVALID_TEXT);
        }
        if (req->operation == LOAD) {
            app->active = app->count++;
            app->tab = tab;
        }
    }
    app->refresh = true;
}
