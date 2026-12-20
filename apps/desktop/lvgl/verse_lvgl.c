#include "shell.h"
#include "sample.h"
#include "paper.h"

#include <lvgl/drivers/windows/lv_windows_display.h>
#include <lvgl/drivers/windows/lv_windows_input.h>
#include <string.h>
#include <stdio.h>
#include <shellapi.h>

void queue_command(VerseApp *app, Command command)
{
    InterlockedCompareExchange(&app->command, (LONG)command, NONE);
}

void create_tab(VerseApp *app, const char *name, const char *text, Mode mode)
{
    int index = app->count;
    if (strlen(name) >= sizeof(app->tabs[0].title) || index >= TAB_COUNT ||
        !verse_application_create_document(
            &app->application, text, mode != READ_MODE)) {
        MessageBoxW(app->window, L"无法创建文档，最多同时打开六个标签。",
                    L"Verse", MB_ICONWARNING);
        return;
    }
    app->active = index;
    ++app->count;
    app->tab = &app->tabs[index];
    app->tab->note = &app->application.documents[index].markdown;
    memcpy(app->tab->title, name, strlen(name) + 1);
    app->tab->mode = mode;
    app->refresh = true;
}

static bool allow_close(VerseApp *app, int index)
{
    Tab *tab = &app->tabs[index];
    if (!aether_markdown_document_dirty(tab->note)) {
        return true;
    }
    wchar_t title[AETHER_MARKDOWN_PATH];
    if (!MultiByteToWideChar(CP_UTF8, 0, tab->title, -1, title, AETHER_MARKDOWN_PATH)) {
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
    if (app->tab->note->path[0]) {
        memcpy(app->closed_path, app->tab->note->path, sizeof(app->closed_path));
    }
    draft_discard(app, app->tab);
    verse_application_close(&app->application, app->active);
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

static void show_revision_history(VerseApp *app)
{
    char message[AETHER_MARKDOWN_BYTES];
    size_t used = 0;
    int32_t count = verse_application_revision_count(&app->application);
    for (int32_t i = 0; i < count; ++i) {
        const char *text = verse_application_revision_text(
            &app->application, i);
        int written = text ? snprintf(
            message + used, sizeof(message) - used,
            "修订 %d：%zu 字节%s\n", (int)(i + 1), strlen(text),
            i == app->tab->note->index ? "（当前）" : "") : -1;
        if (written < 0 || (size_t)written >= sizeof(message) - used) {
            break;
        }
        used += (size_t)written;
    }
    if (!used) {
        memcpy(message, "暂无版本历史", sizeof("暂无版本历史"));
    }
    MessageBoxA(app->window, message, "版本历史", MB_ICONINFORMATION);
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
    lv_lock();
    if (app->dialog_overlay) {
        if (action == DISMISS || action == QUIT) {
            close_toolbar_dialog(app);
        } else if (action == COMMIT_TOOLBAR_DIALOG) {
            commit_toolbar_dialog(app);
        } else if (action == PASTE) {
            toolbar_dialog_paste(app);
        }
        if (action != QUIT) {
            lv_unlock();
            return;
        }
    }
    if (app->paragraph_popup) {
        lv_obj_delete(app->paragraph_popup);
        app->paragraph_popup = NULL;
    }
    if (action == DISMISS || action == MENU || action == COLORS) {
        app->table_tools_open = app->table_click_pending = false;
        table_toolbar_update(app);
    }
    lv_unlock();
    if (action >= UI_ID && action < CODE_ID) {
        choose_theme(app, action);
    } else if (action >= CODE_ID && action < TAB_ID) {
        choose_theme(app, action);
    } else if (action == STATUS_FOCUS) {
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
    } else if (action == NEW_WINDOW) {
        wchar_t path[MAX_PATH];
        UINT length = GetModuleFileNameW(NULL, path, MAX_PATH);
        if (!length || (INT_PTR)ShellExecuteW(app->window, L"open", path,
            NULL, NULL, SW_SHOWNORMAL) <= 32) {
            MessageBoxW(app->window, L"无法打开新窗口。", L"Verse",
                        MB_ICONWARNING);
        }
    } else if (action == VERSION_HISTORY) {
        show_revision_history(app);
    } else if (action == EXPORT_MARKDOWN) {
        export_markdown(app);
    } else if (action == IMPORT_FILE) {
        handle_files(app, OPEN_FILE);
    } else if (action == PREFERENCES) {
        app->menu = COLORS;
        app->refresh = true;
    } else if (action == PRINT_FILE && app->tab && app->tab->note->path[0]) {
        ShellExecuteW(app->window, L"print", app->tab->note->path,
                      NULL, NULL, SW_SHOWNORMAL);
    } else if (action == ABOUT) {
        MessageBoxW(app->window, L"Verse\n\nMarkdown 记录应用 · LVGL 预览",
                    L"关于 Verse", MB_OK | MB_ICONINFORMATION);
    } else if (action == OPEN_WINDOW) {
        handle_files(app, QUICK_OPEN);
    } else if (action == FIND || action == FIND_NEXT ||
               action == FIND_PREVIOUS || action == FIND_CLOSE) {
        find_command(app, action);
    } else if (action == INSERT_TABLE && app->tab && !app->read_only) {
        if (app->refresh) {
            queue_command(app, INSERT_TABLE);
        } else {
            lv_lock();
            open_table_picker(app);
            lv_unlock();
        }
    } else if ((action == IMAGE || action == LINK || action == FORMULA_BLOCK) &&
               app->tab && !app->read_only) {
        if (app->refresh) {
            queue_command(app, action);
        } else {
            lv_lock();
            if (action == IMAGE) {
                (void)open_image_dialog(app);
            } else if (action == LINK) {
                (void)open_link_dialog(app);
            } else {
                (void)open_formula_dialog(app);
            }
            lv_unlock();
        }
    } else if ((inline_style(action) || (action >= UNDERLINE && action <= CLEAR_STYLE)) &&
               app->tab) {
        if (!app->read_only) {
            lv_lock();
            (void)format_command(app, action);
            lv_unlock();
        }
    } else if (action == VIEW_TOOLBAR) {
        app->toolbar = !app->toolbar;
        app->refresh = true;
    } else if (action == VIEW_STATUSBAR) {
        app->statusbar = !app->statusbar;
        app->refresh = true;
    } else if (action == VIEW_READ_ONLY) {
        app->read_only = !app->read_only;
        app->refresh = true;
    } else if (action == VIEW_FULLSCREEN) {
        ShowWindow(app->window, IsZoomed(app->window) ? SW_RESTORE : SW_MAXIMIZE);
        app->fullscreen = IsZoomed(app->window) != FALSE;
        app->refresh = true;
    } else if (action == VIEW_WORD_COUNT && app->tab) {
        char message[128];
        (void)snprintf(message, sizeof(message), "字数：%u",
                       (unsigned)aether_markdown_document_word_count(
                           aether_markdown_document_text(app->tab->note)));
        MessageBoxA(app->window, message, "字数统计", MB_ICONINFORMATION);
    } else if (action == VIEW_NEXT_TAB || action == VIEW_PREVIOUS_TAB) {
        if (app->count) {
            int delta = action == VIEW_NEXT_TAB ? 1 : -1;
            app->active = (app->active + delta + app->count) % app->count;
            verse_application_activate(&app->application, app->active);
            app->tab = &app->tabs[app->active];
            app->refresh = true;
        }
    } else if (action == TABLE_SELECT_CELL && app->tab) {
        lv_lock();
        AetherMarkdownDocument *note = app->tab->note;
        AetherMarkdownRevision *rev = &note->history[note->index];
        AetherMarkdownTableCell cell;
        if (verse_application_table_cell(&app->application, rev->cursor,
                                         &cell) && cell.row != 1) {
            rev->anchor = cell.first;
            rev->cursor = cell.last;
            app->tab->selected_from = (uint32_t)cell.first;
            app->tab->selected_to = (uint32_t)cell.last;
            app->refresh = true;
        }
        lv_unlock();
    } else if (action == DELETE_SELECTION && app->tab) {
        if (app->editor) {
            edit_command(app, CUT);
        } else {
            paper_command(app, CUT);
        }
    } else if (action == LINE_ENDING && app->tab) {
        if (verse_application_toggle_crlf(&app->application)) {
            app->refresh = true;
        }
    } else if ((action == MOVE_UP || action == MOVE_DOWN) && app->tab) {
        if (app->editor) {
            edit_command(app, action);
        } else {
            paper_command(app, action);
        }
    } else if (action >= TABLE_ROW_ABOVE && action <= TABLE_DELETE) {
        if (app->tab && !app->read_only) {
            lv_lock();
            const AetherMarkdownDocument *note = app->tab->note;
            int32_t cursor = app->editor ?
                (int32_t)lv_textarea_get_cursor_pos(app->editor) :
                note->history[note->index].cursor;
            int32_t next;
            AetherMarkdownTableAction edit;
            if (action == TABLE_ROW_ABOVE) {
                edit = AETHER_TABLE_ROW_ABOVE;
            } else if (action == TABLE_ROW_BELOW) {
                edit = AETHER_TABLE_ROW_BELOW;
            } else if (action == TABLE_DELETE_ROW) {
                edit = AETHER_TABLE_DELETE_ROW;
            } else if (action == TABLE_COLUMN_BEFORE) {
                edit = AETHER_TABLE_COLUMN_BEFORE;
            } else if (action == TABLE_COLUMN_AFTER) {
                edit = AETHER_TABLE_COLUMN_AFTER;
            } else if (action == TABLE_DELETE_COLUMN) {
                edit = AETHER_TABLE_DELETE_COLUMN;
            } else if (action == TABLE_COLUMN_LEFT) {
                edit = AETHER_TABLE_COLUMN_LEFT;
            } else if (action == TABLE_COLUMN_RIGHT) {
                edit = AETHER_TABLE_COLUMN_RIGHT;
            } else if (action == TABLE_ALIGN_LEFT) {
                edit = AETHER_TABLE_ALIGN_LEFT;
            } else if (action == TABLE_ALIGN_CENTER) {
                edit = AETHER_TABLE_ALIGN_CENTER;
            } else if (action == TABLE_ALIGN_RIGHT) {
                edit = AETHER_TABLE_ALIGN_RIGHT;
            } else if (action == TABLE_TRANSPOSE) {
                edit = AETHER_TABLE_TRANSPOSE;
            } else {
                edit = AETHER_TABLE_DELETE;
            }
            if (verse_application_table_apply(&app->application, cursor,
                                              edit, &next)) {
                app->tab->selected_from = app->tab->selected_to =
                    (uint32_t)next;
                app->refresh = true;
            } else if (app->status) {
                lv_label_set_text(app->status, "当前单元格不支持此表格操作");
            }
            lv_unlock();
        }
    } else if (action >= PARAGRAPH && action <= HORIZONTAL_RULE && app->tab) {
        if (!app->read_only) {
            lv_lock();
            change_paragraph(app, action);
            lv_unlock();
        }
    } else if (action == NEW_NOTE) {
        create_tab(app, "未命名.md", "", READ_MODE);
    } else if (action == MEETING) {
        create_tab(app, "会议纪要.md", "# 会议纪要\n\n## 议题\n\n"
                   "## 决议\n\n## 待办事项\n\n- [ ] ", SPLIT_MODE);
    } else if (action == SAMPLE) {
        create_tab(app, "雨后手记.md", (const char *)sample, READ_MODE);
    } else if ((action == UNDO || action == REDO) && app->tab) {
        if (verse_application_history(
                &app->application, action == UNDO ? -1 : 1)) {
            AetherMarkdownDocument *note = app->tab->note;
            AetherMarkdownRevision *rev = &note->history[note->index];
            app->tab->selected_from = (uint32_t)rev->anchor;
            app->tab->selected_to = (uint32_t)rev->cursor;
            app->reveal = true;
            app->refresh = true;
        }
    } else if (action == TOGGLE_SIDE) {
        app->sidebar = !app->sidebar;
        app->refresh = true;
    } else if (action == MENU || action == COLORS) {
        app->menu = previous == action ? NONE : action;
        app->refresh = true;
    } else if (action == CLEAR_RECENT) {
        app->recent_count = 0;
    } else if (action >= ENCODING_ID && action < ENCODING_ID + AETHER_MARKDOWN_ENCODING_COUNT) {
        handle_files(app, action);
    } else if ((action >= FILE_ID && action < RECENT_ID) ||
               (action >= RECENT_ID) ||
               (action >= OPEN_FILE && action <= SAVE_AS) ||
               (action >= QUICK_OPEN && action <= FILE_PROPERTIES)) {
        handle_files(app, action);
    } else if ((action >= TAB_ID && action < FILE_ID) || action == NEXT_TAB) {
        if (app->count && (action == NEXT_TAB || (int)action - TAB_ID < app->count)) {
            app->active = action == NEXT_TAB ? (app->active + 1) % app->count :
                          (int)action - TAB_ID;
            verse_application_activate(&app->application, app->active);
            app->tab = &app->tabs[app->active];
            app->refresh = true;
        }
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
        if (previous != NONE) {
            remember_view(app);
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
        if (app->paper && !app->editor && !app->transition) {
            paper_update_selection_ui(app);
        }
        editor_toolbar_update(app);
        Command action = (Command)InterlockedExchange(&app->command, NONE);
        if (app->draft_job && (action == QUIT || action == CLOSE_TAB ||
                               (action >= ENCODING_ID &&
                                action < ENCODING_ID + AETHER_MARKDOWN_ENCODING_COUNT))) {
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

int verse_run(VerseApp *app)
{
    int count = 0;
    wchar_t **options = CommandLineToArgvW(GetCommandLineW(), &count);
    if ((options && count == 2 && !wcscmp(options[1], L"--sample")) ||
        GetEnvironmentVariableW(L"VERSE_START_SAMPLE", NULL, 0) != 0) {
        dispatch(app, SAMPLE);
    }
    LocalFree(options);
    draft_restore(app);
    run(app);
    return 0;
}
