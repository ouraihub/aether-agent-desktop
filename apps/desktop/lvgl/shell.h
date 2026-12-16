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
    UI_ID = 100, CODE_ID = 120, TAB_ID = 150, FILE_ID = 200
} Command;

typedef enum Mode { READ_MODE, SOURCE_MODE, SPLIT_MODE } Mode;
typedef struct Tab {
    Note note;
    Mode mode;
    int32_t scroll, source_scroll;
    uint32_t selected_from, selected_to;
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
    bool sidebar, refresh, preview, restore;
    Command menu;
    Tab tabs[TAB_COUNT];
    Tab *tab;
    NoteRequest folder, request;
    HANDLE worker;
    lv_obj_t *screen, *paper, *document, *editor, *status, *marker, *side;
    lv_obj_t *format;
    int32_t anchor;
} VerseApp;

void load_fonts(FontStore *store);
void release_fonts(FontStore *store);
void show_shell(VerseApp *app);
void show_content(VerseApp *app);
void remember_view(VerseApp *app);
void edit_command(VerseApp *app, Command command);
void update_preview(VerseApp *app);
void queue_command(VerseApp *app, Command command);
bool bind_window(VerseApp *app);
void handle_files(VerseApp *app, Command command);
void complete_files(VerseApp *app);
void create_tab(VerseApp *app, const char *name, const char *text, Mode mode);
#endif
