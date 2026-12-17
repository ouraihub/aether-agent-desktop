#ifndef VERSE_SHELL_H
#define VERSE_SHELL_H

#include <windows.h>
#include "markdown.h"
#include "notebook.h"
#include "palettes.h"

#define TAB_COUNT 6

typedef struct FontData {
    void *base;
    size_t size;
} FontData;

typedef struct FontStore {
    FontData data[4];
    lv_font_t *owned[8];
    int count;
    VerseFonts fonts;
    const lv_font_t *brand;
} FontStore;

typedef enum Command {
    NONE, NEW_NOTE, MEETING, SAMPLE, OPEN_FILE, OPEN_DIR, SAVE_FILE, SAVE_AS,
    CLOSE_TAB, QUIT, NEXT_TAB, TOGGLE_SIDE, TOGGLE_SOURCE, TOGGLE_SPLIT,
    MENU, COLORS, SYNTAX, UNDO, REDO, COPY, CUT, PASTE, SELECT_ALL, BOLD,
    ITALIC, STRIKE, INLINE_CODE, HIGHLIGHT, LINK, DISMISS,
    STATUS_FOCUS, STATUS_KEYBOARD,
    WINDOW_MINIMIZE, WINDOW_MAXIMIZE, WINDOW_CLOSE,
    UI_ID = 100, CODE_ID = 120, TAB_ID = 150, FILE_ID = 200
} Command;

typedef enum Mode { READ_MODE, SOURCE_MODE, SPLIT_MODE } Mode;
typedef struct Tab {
    Note note;
    Mode mode;
    int32_t scroll, source_scroll;
    uint32_t selected_from, selected_to;
    wchar_t draft_key[64];
    HANDLE lease;
    bool checkpoint;
    uint64_t due, saved_change;
    char title[NOTE_PATH * 4];
} Tab;

typedef struct VerseApp {
    HWND window;
    WNDPROC driver;
    LONG command;
    LONG closing;
    int32_t width, height;
    FontStore store;
    VerseTheme theme;
    int ui, code, count, active;
    bool sidebar, refresh, preview, restore, focus_mode;
    Command menu;
    Tab tabs[TAB_COUNT];
    Tab *tab;
    NoteRequest folder, request;
    HANDLE worker;
    lv_obj_t *screen, *paper, *document, *editor, *status, *stats, *marker, *side;
    lv_obj_t *format;
    int32_t anchor;
    struct PaperMap *map;
    struct DraftJob *draft_job;
    bool dragging, reveal, transition, window_moving;
    POINT window_drag_origin, window_drag_position;
    int32_t goal_x;
    wchar_t surrogate;
} VerseApp;

void load_fonts(FontStore *store);
void release_fonts(FontStore *store);
void show_shell(VerseApp *app);
void show_content(VerseApp *app);
void source_commit(VerseApp *app, const char *utf8);
bool copy_text(HWND window, const char *text, int size);
bool paste_text(HWND window, char *value);
void paper_render(VerseApp *app);
void paper_attach(VerseApp *app);
void paper_reveal(VerseApp *app);
bool paper_caret(VerseApp *app, lv_area_t *area);
bool paper_message(VerseApp *app, UINT msg, WPARAM key, LPARAM data);
void commit_input(VerseApp *app, const char *utf8);
void paper_command(VerseApp *app, Command command);
void draft_restore(VerseApp *app);
void draft_tick(VerseApp *app);
void draft_discard(VerseApp *app, Tab *tab);
void remember_view(VerseApp *app);
void edit_command(VerseApp *app, Command command);
void update_preview(VerseApp *app);
void update_status(VerseApp *app);
void queue_command(VerseApp *app, Command command);
bool bind_window(VerseApp *app);
void handle_files(VerseApp *app, Command command);
void complete_files(VerseApp *app);
void create_tab(VerseApp *app, const char *name, const char *text, Mode mode);
#endif
