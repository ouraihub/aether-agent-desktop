#include "shell.h"
#include "sample.h"
#include "paper.h"

#include <lvgl/drivers/windows/lv_windows_display.h>
#include <lvgl/drivers/windows/lv_windows_input.h>
#include <string.h>
#include <shellapi.h>

void queue_command(VerseApp *app, Command command)
{
    InterlockedCompareExchange(&app->command, (LONG)command, NONE);
}

void create_tab(VerseApp *app, const char *name, const char *text, Mode mode)
{
    if (strlen(name) >= sizeof(app->tabs[0].title) || app->count >= TAB_COUNT ||
        !note_start(&app->tabs[app->count].note, text, mode != READ_MODE)) {
        MessageBoxW(app->window, L"无法创建文档，最多同时打开六个标签。",
                    L"Verse", MB_ICONWARNING);
        return;
    }
    app->active = app->count++;
    app->tab = &app->tabs[app->active];
    memcpy(app->tab->title, name, strlen(name) + 1);
    app->tab->mode = mode;
    app->refresh = true;
}

static bool allow_close(VerseApp *app, int index)
{
    Tab *tab = &app->tabs[index];
    if (!note_dirty(&tab->note)) {
        return true;
    }
    wchar_t title[NOTE_PATH];
    if (!MultiByteToWideChar(CP_UTF8, 0, tab->title, -1, title, NOTE_PATH)) {
        return false;
    }
    return MessageBoxW(app->window, L"放弃此文档的未保存修改？\n"
                        L"选择“否”返回编辑，按 Ctrl+S 保存。", title,
                        MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) == IDYES;
}

static void close_tab(VerseApp *app)
{
    if (!app->tab || !allow_close(app, app->active)) {
        return;
    }
    draft_discard(app, app->tab);
    note_clear(&app->tab->note);
    --app->count;
    memmove(app->tab, app->tab + 1,
            (size_t)(app->count - app->active) * sizeof(Tab));
    memset(&app->tabs[app->count], 0, sizeof(Tab));
    if (app->active && app->active == app->count) {
        --app->active;
    }
    app->tab = app->count ? &app->tabs[app->active] : NULL;
    app->refresh = true;
}

static void choose_theme(VerseApp *app, Command action)
{
    if (action >= CODE_ID) {
        app->code = action - CODE_ID;
    } else {
        app->ui = action - UI_ID;
    }
    verse_palette(&app->theme, app->ui, app->code);
    if (!verse_save_preferences(app->ui, app->code)) {
        MessageBoxW(app->window, L"无法保存外观偏好，本次切换仍然有效。",
                    L"Verse", MB_ICONWARNING);
    }
    app->refresh = true;
}

static void dispatch(VerseApp *app, Command action)
{
    Command previous = app->menu;
    app->menu = NONE;
    app->refresh = app->refresh || previous != NONE;
    if (action == STATUS_FOCUS) {
        app->focus_mode = !app->focus_mode;
        app->refresh = true;
    } else if (action == STATUS_KEYBOARD) {
        wchar_t keyboard[MAX_PATH];
        UINT length = GetSystemDirectoryW(keyboard, MAX_PATH);
        bool started = length && length + 8 < MAX_PATH;
        if (started) {
            memcpy(keyboard + length, L"\\osk.exe", sizeof(L"\\osk.exe"));
        }
        started = started && (INT_PTR)ShellExecuteW(app->window, L"open",
            keyboard, NULL, NULL, SW_SHOWNORMAL) > 32;
        if (!started && app->status) {
            lv_lock();
            lv_label_set_text(app->status, "无法启动屏幕键盘");
            lv_unlock();
        }
    } else if (action == WINDOW_MINIMIZE) {
        ShowWindow(app->window, SW_MINIMIZE);
    } else if (action == WINDOW_MAXIMIZE) {
        ShowWindow(app->window, IsZoomed(app->window) ? SW_RESTORE : SW_MAXIMIZE);
        app->refresh = true;
    } else if (action == WINDOW_CLOSE) {
        PostMessageW(app->window, WM_CLOSE, 0, 0);
    } else if (action == QUIT) {
        for (int i = 0; i < app->count; ++i) {
            if (!allow_close(app, i)) {
                return;
            }
        }
        for (int i = 0; i < app->count; ++i) {
            draft_discard(app, &app->tabs[i]);
        }
        InterlockedExchange(&app->closing, 1);
        if (!PostMessageW(app->window, WM_APP + 1, 0, 0)) {
            InterlockedExchange(&app->closing, 0);
        }
    } else if (action == CLOSE_TAB) {
        close_tab(app);
    } else if (action == NEW_NOTE) {
        create_tab(app, "未命名.md", "", READ_MODE);
    } else if (action == MEETING) {
        create_tab(app, "会议纪要.md", "# 会议纪要\n\n## 议题\n\n"
                   "## 决议\n\n## 待办事项\n\n- [ ] ", SPLIT_MODE);
    } else if (action == SAMPLE) {
        create_tab(app, "雨后手记.md", (const char *)sample, READ_MODE);
    } else if ((action == UNDO || action == REDO) && app->tab) {
        if (note_step(&app->tab->note, action == UNDO ? -1 : 1)) {
            Note *note = &app->tab->note;
            Revision *rev = &note->history[note->index];
            app->tab->selected_from = (uint32_t)rev->anchor;
            app->tab->selected_to = (uint32_t)rev->cursor;
            app->reveal = true;
            app->refresh = true;
        }
    } else if (action == TOGGLE_SIDE) {
        app->sidebar = !app->sidebar;
        app->refresh = true;
    } else if (action == MENU || action == COLORS || action == SYNTAX) {
        app->menu = previous == action ? NONE : action;
        app->refresh = true;
    } else if (action >= FILE_ID || (action >= OPEN_FILE && action <= SAVE_AS)) {
        handle_files(app, action);
    } else if (action >= TAB_ID || action == NEXT_TAB) {
        if (app->count && (action == NEXT_TAB || (int)action - TAB_ID < app->count)) {
            app->active = action == NEXT_TAB ? (app->active + 1) % app->count :
                          (int)action - TAB_ID;
            app->tab = &app->tabs[app->active];
            app->refresh = true;
        }
    } else if (action >= UI_ID) {
        choose_theme(app, action);
    } else if (app->tab && (action == TOGGLE_SOURCE || action == TOGGLE_SPLIT)) {
        Mode mode = action == TOGGLE_SPLIT ? SPLIT_MODE : SOURCE_MODE;
        app->tab->mode = app->tab->mode == mode ? READ_MODE : mode;
        app->refresh = true;
    } else if (app->tab && action != DISMISS) {
        lv_lock();
        if (app->editor) {
            edit_command(app, action);
        } else {
            paper_command(app, action);
        }
        lv_unlock();
    }
}

static void run(VerseApp *app)
{
    for (;;) {
        lv_lock();
        if (!lv_display_get_next(NULL)) {
            lv_unlock();
            break;
        }
        if (!app->refresh && (app->width != lv_obj_get_width(app->screen) ||
                             app->height != lv_obj_get_height(app->screen))) {
            remember_view(app);
            app->refresh = true;
        }
        if (app->refresh) {
            app->width = lv_obj_get_width(app->screen);
            app->height = lv_obj_get_height(app->screen);
            show_shell(app);
            app->refresh = false;
        }
        app->transition = InterlockedCompareExchange(&app->closing, 0, 0) != 0;
        uint32_t delay = lv_timer_handler();
        if (app->preview) {
            update_preview(app);
        }
        Command action = (Command)InterlockedExchange(&app->command, NONE);
        if (app->draft_job && (action == QUIT || action == CLOSE_TAB)) {
            queue_command(app, action);
            action = NONE;
        }
        bool finished = app->worker && WaitForSingleObject(app->worker, 0) == WAIT_OBJECT_0;
        if (action || finished) {
            remember_view(app);
            app->transition = true;
        }
        lv_unlock();
        if (action || finished) {
            SendMessageW(app->window, WM_CANCELMODE, 0, 0);
        }
        if (!action && !InterlockedCompareExchange(&app->closing, 0, 0)) {
            draft_tick(app);
        }
        /* Dialogs, file requests and close prompts never hold the LVGL lock. */
        if (app->worker) {
            if (finished) {
                complete_files(app);
            }
            if (action == QUIT) {
                queue_command(app, QUIT);
            } else if (action && app->status && app->tab && !app->refresh) {
                lv_lock();
                lv_label_set_text(app->status, "文件操作进行中，请稍后重试");
                lv_unlock();
            }
        } else if (action && !InterlockedCompareExchange(&app->closing, 0, 0)) {
            dispatch(app, action);
        }
        lv_sleep_ms(delay > 15 ? 15 : delay + 1);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show)
{
    (void)instance;
    (void)previous;
    (void)show;
    (void)args;
    static VerseApp app;
    static PaperMap map;
    app.map = &map;
    app.transition = true;
    app.sidebar = true;
    app.refresh = true;
    verse_load_preferences(&app.ui, &app.code);
    verse_palette(&app.theme, app.ui, app.code);
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    lv_init();
    load_fonts(&app.store);
    lv_display_t *display = lv_windows_create_display(
        L"Verse", 1240, 820, 100, false, false);
    int result = 1;
    if (!display) {
        goto cleanup;
    }
    lv_lock();
    app.window = lv_windows_get_display_window_handle(display);
    app.screen = lv_screen_active();
    bool ready = lv_windows_acquire_pointer_indev(display) &&
                 lv_windows_acquire_keypad_indev(display);
    lv_unlock();
    if (!ready || !bind_window(&app)) {
        PostMessageW(app.window, WM_CLOSE, 0, 0);
        goto cleanup;
    }
    int count = 0;
    wchar_t **options = CommandLineToArgvW(GetCommandLineW(), &count);
    if (options && count == 2 && !wcscmp(options[1], L"--sample")) {
        dispatch(&app, SAMPLE);
    }
    LocalFree(options);
    draft_restore(&app);
    run(&app);
    result = 0;
cleanup:
    for (int i = 0; i < app.count; ++i) {
        if (app.tabs[i].lease) {
            CloseHandle(app.tabs[i].lease);
        }
        note_clear(&app.tabs[i].note);
    }
    release_fonts(&app.store);
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    return result;
}
