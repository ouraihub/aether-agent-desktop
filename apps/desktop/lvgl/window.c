#include "shell.h"
#include <commdlg.h>
#include <lvgl/drivers/windows/lv_windows_input.h>
#include <process.h>
#include <shlobj.h>
#include <wchar.h>

static Command shortcut(WPARAM key)
{
    switch (key) {
        case 'O': return OPEN_FILE;
        case 'N': return NEW_NOTE;
        case 'S': return GetKeyState(VK_SHIFT) < 0 ? SAVE_AS : SAVE_FILE;
        case 'W': return CLOSE_TAB;
        case 'Z': return UNDO;
        case 'Y': return REDO;
        case 'X': return CUT;
        case 'C': return COPY;
        case 'V': return PASTE;
        case 'A': return SELECT_ALL;
        case 'B': return BOLD;
        case 'I': return ITALIC;
        case 'K': return LINK;
        case VK_TAB: return NEXT_TAB;
        default: return NONE;
    }
}

static LRESULT CALLBACK window_proc(HWND window, UINT msg, WPARAM key, LPARAM data)
{
    VerseApp *app = GetPropW(window, L"Verse.Owner");
    if (msg == WM_CLOSE) {
        InterlockedExchange(&app->command, QUIT);
        return 0;
    }
    if (msg == WM_APP + 1 && InterlockedCompareExchange(&app->closing, 0, 0)) {
        if (!DestroyWindow(window)) {
            InterlockedExchange(&app->closing, 0);
        }
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        LRESULT result = CallWindowProcW(app->driver, window, msg, key, data);
        RemovePropW(window, L"Verse.Owner");
        return result;
    }
    if (msg == WM_PRINTCLIENT || (msg == WM_PRINT && (data & PRF_CLIENT))) {
        if (msg == WM_PRINT) {
            CallWindowProcW(app->driver, window, msg, key, data & ~PRF_CLIENT);
        }
        RECT bounds;
        POINT point = {0};
        if (msg == WM_PRINT) {
            GetWindowRect(window, &bounds);
            ClientToScreen(window, &point);
            point.x -= bounds.left;
            point.y -= bounds.top;
        }
        /* Print the same direct-mode buffer the Windows driver flushes.
         * Screen DCs may contain occlusion, stale frames or another window. */
        lv_lock();
        lv_display_t *display = lv_display_get_default();
        lv_draw_buf_t *buffer = display ? lv_display_get_buf_active(display) : NULL;
        if (buffer && buffer->data && buffer->header.stride == 4 * buffer->header.w) {
            BITMAPINFO image = {0};
            image.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            image.bmiHeader.biWidth = (LONG)buffer->header.w;
            image.bmiHeader.biHeight = -(LONG)buffer->header.h;
            image.bmiHeader.biPlanes = 1;
            image.bmiHeader.biBitCount = 32;
            SetDIBitsToDevice((HDC)key, point.x, point.y, buffer->header.w,
                              buffer->header.h, 0, 0, 0, buffer->header.h,
                              buffer->data, &image, DIB_RGB_COLORS);
        }
        lv_unlock();
        return 0;
    }
    if (msg == WM_GETMINMAXINFO) {
        MINMAXINFO *limits = (MINMAXINFO *)data;
        limits->ptMinTrackSize = (POINT){680, 530};
        return 0;
    }
    /* The Windows driver samples the last mouse move, not the position in
     * the button message. Keep click coordinates correct even on touch. */
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP) {
        lv_lock();
        CallWindowProcW(app->driver, window, WM_MOUSEMOVE, key, data);
        LRESULT result = CallWindowProcW(app->driver, window, msg, key, data);
        lv_indev_t *pointer = lv_windows_acquire_pointer_indev(lv_display_get_default());
        if (pointer) {
            lv_indev_read(pointer);
        }
        lv_unlock();
        return result;
    }
    if (msg == WM_KEYDOWN && key == VK_ESCAPE) {
        queue_command(app, DISMISS);
        return 0;
    }
    if (msg == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0) {
        Command command = shortcut(key);
        if (command != NONE) {
            queue_command(app, command);
            return 0;
        }
    }
    if (msg == WM_MOUSEWHEEL) {
        lv_lock();
        POINT point = {(short)LOWORD(data), (short)HIWORD(data)};
        ScreenToClient(window, &point);
        lv_obj_t *target = point.x < 264 && app->side ? app->side : app->paper;
        if (app->editor) {
            lv_area_t bounds;
            lv_obj_get_coords(app->editor, &bounds);
            if (point.x >= bounds.x1 && point.x <= bounds.x2) {
                target = app->editor;
            }
        }
        if (target) {
            lv_obj_scroll_by(target, 0, GET_WHEEL_DELTA_WPARAM(key) / 2,
                             LV_ANIM_OFF);
        }
        lv_unlock();
        return 0;
    }
    return CallWindowProcW(app->driver, window, msg, key, data);
}

bool bind_window(VerseApp *app)
{
    app->driver = (WNDPROC)GetWindowLongPtrW(app->window, GWLP_WNDPROC);
    return app->driver && SetPropW(app->window, L"Verse.Owner", app) &&
           SetWindowLongPtrW(app->window, GWLP_WNDPROC, (LONG_PTR)window_proc);
}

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
