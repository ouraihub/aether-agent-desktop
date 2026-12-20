#include "shell.h"

#include <commctrl.h>
#include <shlobj.h>
#include <string.h>
#include <wchar.h>

/* A modal Win32 dialog can run without holding the LVGL lock. Its stack state
 * borrows the stable folder and recent lists for the duration of the dialog. */
typedef struct QuickPicker {
    const VerseApp *app;
    HWND list;
    Command selected;
} QuickPicker;

enum { QUERY_ID = 101, LIST_ID = 102 };

static bool contains(const wchar_t *text, const wchar_t *query)
{
    size_t length = wcslen(query);
    size_t size = wcslen(text);
    for (size_t i = 0; i + length <= size; ++i) {
        if (!length || CompareStringOrdinal(text + i, (int)length,
                                             query, (int)length, TRUE) == CSTR_EQUAL) {
            return true;
        }
    }
    return false;
}

static void add_match(HWND list, const wchar_t *name, Command cmd, const wchar_t *query)
{
    if (contains(name, query)) {
        LRESULT index = SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)name);
        if (index >= 0) {
            SendMessageW(list, LB_SETITEMDATA, (WPARAM)index, cmd);
        }
    }
}

static void filter(HWND dialog, const QuickPicker *picker)
{
    wchar_t query[AETHER_MARKDOWN_PATH];
    if (!GetDlgItemTextW(dialog, QUERY_ID, query, AETHER_MARKDOWN_PATH)) {
        query[0] = 0;
    }
    HWND list = picker->list;
    const VerseApp *app = picker->app;
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < app->folder.count; ++i) {
        add_match(list, app->folder.files[i], (Command)(FILE_ID + i), query);
    }
    for (int i = 0; i < app->recent_count; ++i) {
        const wchar_t *path = app->recent[i];
        const wchar_t *leaf = wcsrchr(path, L'\\');
        size_t prefix = (size_t)(leaf + 1 - path);
        size_t root = wcslen(app->folder.path);
        if (root && (prefix == root || prefix == root + 1) &&
            CompareStringOrdinal(path, (int)root, app->folder.path,
                                  (int)root, TRUE) == CSTR_EQUAL) {
            bool listed = false;
            for (int j = 0; j < app->folder.count && !listed; ++j) {
                listed = !_wcsicmp(leaf + 1, app->folder.files[j]);
            }
            if (listed) {
                continue;
            }
        }
        add_match(list, path, (Command)(RECENT_ID + i), query);
    }
    bool found = SendMessageW(list, LB_SETCURSEL, 0, 0) != LB_ERR;
    EnableWindow(GetDlgItem(dialog, IDOK), found);
}

static HWND control(HWND dialog, const wchar_t *type, const wchar_t *name,
                    DWORD style, int id, RECT rect)
{
    if (!MapDialogRect(dialog, &rect)) {
        return NULL;
    }
    HWND child = CreateWindowExW(0, type, name, WS_CHILD | WS_VISIBLE | style,
        rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
        dialog, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (child) {
        SendMessageW(child, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    }
    return child;
}

static INT_PTR CALLBACK quick_proc(HWND dialog, UINT message, WPARAM key, LPARAM data)
{
    if (message == WM_INITDIALOG) {
        QuickPicker *picker = (QuickPicker *)data;
        SetWindowTextW(dialog, L"快速打开");
        HWND query = control(dialog, L"EDIT", L"", WS_BORDER | WS_TABSTOP |
                             ES_AUTOHSCROLL, QUERY_ID, (RECT){8, 8, 332, 22});
        picker->list = control(dialog, L"LISTBOX", L"", WS_BORDER | WS_VSCROLL |
                               WS_TABSTOP | LBS_NOTIFY, LIST_ID, (RECT){8, 28, 332, 148});
        if (!query || !picker->list ||
            !control(dialog, L"BUTTON", L"打开", WS_TABSTOP | BS_DEFPUSHBUTTON,
                     IDOK, (RECT){216, 155, 271, 171}) ||
            !control(dialog, L"BUTTON", L"取消", WS_TABSTOP,
                     IDCANCEL, (RECT){277, 155, 332, 171})) {
            EndDialog(dialog, -1);
            return TRUE;
        }
        SetWindowLongPtrW(dialog, DWLP_USER, data);
        SendMessageW(query, EM_LIMITTEXT, AETHER_MARKDOWN_PATH - 1, 0);
        SendMessageW(query, EM_SETCUEBANNER, TRUE, (LPARAM)L"输入文件名筛选");
        filter(dialog, picker);
        SetFocus(query);
        return FALSE;
    }
    if (message == WM_CLOSE || (message == WM_COMMAND && LOWORD(key) == IDCANCEL)) {
        EndDialog(dialog, 0);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        QuickPicker *picker = (QuickPicker *)GetWindowLongPtrW(dialog, DWLP_USER);
        if (picker && LOWORD(key) == QUERY_ID && HIWORD(key) == EN_CHANGE) {
            filter(dialog, picker);
        } else if (picker && (LOWORD(key) == IDOK ||
                   (LOWORD(key) == LIST_ID && HIWORD(key) == LBN_DBLCLK))) {
            LRESULT index = SendMessageW(picker->list, LB_GETCURSEL, 0, 0);
            if (index != LB_ERR) {
                picker->selected = (Command)SendMessageW(picker->list, LB_GETITEMDATA,
                                                         (WPARAM)index, 0);
                EndDialog(dialog, 1);
            }
        }
    }
    return FALSE;
}

Command quick_picker(const VerseApp *app)
{
    /* Empty menu, default class, then an empty title immediately after the
     * packed template. Controls are created by WM_INITDIALOG. */
    union {
        DWORD alignment;
        unsigned char bytes[sizeof(DLGTEMPLATE) + 3 * sizeof(WORD)];
    } layout = {0};
    DLGTEMPLATE dialog = {0};
    dialog.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER;
    dialog.cx = 340;
    dialog.cy = 179;
    memcpy(layout.bytes, &dialog, sizeof(dialog));
    QuickPicker picker = {.app = app};
    INT_PTR result = DialogBoxIndirectParamW(GetModuleHandleW(NULL),
        (const DLGTEMPLATE *)layout.bytes, app->window, quick_proc, (LPARAM)&picker);
    if (result < 0) {
        MessageBoxW(app->window, L"无法打开文件筛选窗口。", L"Verse", MB_ICONWARNING);
    }
    return result > 0 ? picker.selected : NONE;
}

static bool reveal(const wchar_t *path)
{
    PIDLIST_ABSOLUTE file = ILCreateFromPathW(path);
    if (!file) {
        return false;
    }
    HRESULT result = SHOpenFolderAndSelectItems(file, 0, NULL, 0);
    ILFree(file);
    return SUCCEEDED(result);
}

void show_file_details(const VerseApp *app, Command command)
{
    if (!app->tab) {
        return;
    }
    const AetherMarkdownDocument *note = app->tab->note;
    const wchar_t *path = note->path;
    if (command == FILE_PROPERTIES) {
        wchar_t message[AETHER_MARKDOWN_PATH + 128];
        wchar_t encoding[32];
        const char *name = aether_markdown_encoding_name(note->encoding);
        int converted = MultiByteToWideChar(CP_UTF8, 0, name, -1,
                                             encoding, _countof(encoding));
        int n = converted ? swprintf_s(message, _countof(message),
            L"路径：%ls\n编码：%ls%ls\n换行：%ls\n正文：%zu 字节（UTF-8）\n状态：%ls",
            *path ? path : L"未保存到文件", encoding,
            note->bom ? L" BOM" : L"",
            note->crlf ? L"CRLF" : L"LF", strlen(aether_markdown_document_text(note)),
            aether_markdown_document_dirty(note) ? L"有未保存修改" : L"无未保存修改") : -1;
        if (n >= 0) {
            MessageBoxW(app->window, message, L"文档属性", MB_ICONINFORMATION);
            return;
        }
    } else if (*path) {
        if (command == REVEAL_FILE && reveal(path)) {
            return;
        }
        if (command == COPY_PATH) {
            char utf8[AETHER_MARKDOWN_PATH * 4];
            int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1,
                                        utf8, sizeof(utf8), NULL, NULL);
            if (n > 1 && copy_text(app->window, utf8, n - 1)) {
                return;
            }
        }
    }
    MessageBoxW(app->window, L"文件操作失败，请检查文件或剪贴板。",
                L"Verse", MB_ICONWARNING);
}
