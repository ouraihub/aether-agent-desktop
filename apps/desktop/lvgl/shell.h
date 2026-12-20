#ifndef VERSE_SHELL_H
#define VERSE_SHELL_H

#include <windows.h>
#include "markdown.h"
#include "aether/markdown/storage.h"
#include "verse_application.h"
#include "palettes.h"

#define TAB_COUNT 6
#define RECENT_COUNT 8

typedef struct FontData {
    void *base;
    size_t size;
} FontData;

typedef struct FontStore {
    FontData data[9];
    lv_font_t *owned[21];
    lv_font_t oblique[5];
    int count;
    VerseFonts fonts;
    const lv_font_t *brand;
} FontStore;

typedef enum Command {
    NONE, NEW_NOTE, MEETING, SAMPLE, OPEN_FILE, OPEN_DIR, SAVE_FILE, SAVE_AS,
    CLOSE_TAB, QUIT, NEXT_TAB, TOGGLE_SIDE, TOGGLE_SOURCE, TOGGLE_SPLIT,
    MENU, COLORS, UNDO, REDO, COPY, CUT, PASTE, SELECT_ALL, BOLD,
    ITALIC, STRIKE, INLINE_CODE, HIGHLIGHT, LINK, UNDERLINE,
    FORMULA_INLINE, SUBSCRIPT, SUPERSCRIPT, COMMENT, LINK_REMOVE, IMAGE,
    IMAGE_SIZE, CLEAR_STYLE, COPY_AS, PASTE_AS,
    DELETE_SELECTION, MOVE_UP, MOVE_DOWN, LINE_ENDING, SELECT_MENU, DISMISS,
    STATUS_FOCUS, STATUS_KEYBOARD,
    WINDOW_MINIMIZE, WINDOW_MAXIMIZE, WINDOW_CLOSE, ABOUT, OPEN_WINDOW,
    FIND, FIND_NEXT, FIND_PREVIOUS, FIND_CLOSE, TABLE_SELECT_CELL,
    VIEW_TOOLBAR, VIEW_STATUSBAR, VIEW_READ_ONLY, VIEW_FULLSCREEN,
    VIEW_WORD_COUNT, VIEW_NEXT_TAB, VIEW_PREVIOUS_TAB,
    PARAGRAPH, HEADING_1, HEADING_2, HEADING_3, HEADING_4, HEADING_5,
    HEADING_6, QUOTE, BULLET, NUMBERED, PROMOTE_HEADING, DEMOTE_HEADING,
    INSERT_TABLE, TABLE_MENU, TABLE_ROW_ABOVE, TABLE_ROW_BELOW, TABLE_DELETE_ROW,
    TABLE_COLUMN_BEFORE, TABLE_COLUMN_AFTER, TABLE_DELETE_COLUMN,
    TABLE_COLUMN_LEFT, TABLE_COLUMN_RIGHT, TABLE_ALIGN_LEFT, TABLE_ALIGN_CENTER,
    TABLE_ALIGN_RIGHT, TABLE_TRANSPOSE, TABLE_DELETE,
    CODE_BLOCK, FORMULA_BLOCK, MERMAID_BLOCK,
    TASK_LIST, TOGGLE_TASK, INDENT, OUTDENT, INSERT_ABOVE, INSERT_BELOW,
    FOOTNOTE, HORIZONTAL_RULE,
    QUICK_OPEN, RECENT_MENU, REOPEN_CLOSED, SAVE_ALL, RENAME_FILE,
    REVEAL_FILE, COPY_PATH, FILE_PROPERTIES, NEW_WINDOW, VERSION_HISTORY,
    REOPEN_ENCODING, IMPORT_FILE, EXPORT_FILE, EXPORT_MARKDOWN, EXPORT_HTML,
    EXPORT_TEXT, PRINT_FILE, PREFERENCES,
    UNAVAILABLE, CLEAR_RECENT, COMMIT_TOOLBAR_DIALOG,
    ENCODING_ID = 1500,
    UI_ID = 1000, CODE_ID = 1100, TAB_ID = 1200, FILE_ID = 1300, RECENT_ID = 1400
} Command;

typedef enum Mode { READ_MODE, SOURCE_MODE, SPLIT_MODE } Mode;
typedef struct Tab {
    AetherMarkdownDocument *note;
    Mode mode;
    int32_t scroll, source_scroll;
    uint32_t selected_from, selected_to;
    wchar_t draft_key[64];
    HANDLE lease;
    bool checkpoint;
    uint64_t due, saved_change;
    char title[AETHER_MARKDOWN_PATH * 4];
} Tab;

typedef struct VerseApp {
    HWND window;
    WNDPROC driver;
    LONG command;
    LONG closing;
    int32_t width, height, menu_dpi;
    FontStore store;
    VerseTheme theme;
    VerseApplication application;
    int ui, code, count, active;
    bool sidebar, refresh, preview, restore, focus_mode;
    bool toolbar, statusbar, read_only, fullscreen;
    Command menu;
    Tab tabs[TAB_COUNT];
    Tab *tab;
    wchar_t recent[RECENT_COUNT][AETHER_MARKDOWN_PATH], closed_path[AETHER_MARKDOWN_PATH];
    int recent_count, request_tab, save_next;
    bool saving_all, reload_encoding;
    AetherMarkdownStorageRequest folder, request;
    HANDLE worker;
    lv_obj_t *screen, *paper, *document, *editor, *status, *stats, *marker, *side;
    lv_obj_t *encoding_status;
    lv_obj_t *format, *editor_tools, *paragraph_popup, *tooltip;
    lv_obj_t *tooltip_owner;
    lv_obj_t *menu_row, *flyout, *submenu, *submenu_row;
    int32_t anchor;
    struct PaperMap *map;
    AetherMdInline *inline_model;
    const AetherMarkdownDocument *inline_note;
    const char *inline_source;
    uint64_t inline_change;
    AetherMdFormatState inline_state;
    int32_t inline_first, inline_last;
    bool inline_state_valid;
    struct DraftJob *draft_job;
    lv_obj_t *find_bar, *find_input;
    lv_obj_t *dialog_overlay, *link_dialog, *link_address, *link_text, *link_title;
    lv_obj_t *image_dialog, *image_source, *image_alt;
    lv_obj_t *dialog_controls[5];
    size_t dialog_control_count;
    lv_obj_t *table_toolbar, *pressed_task_checkbox;
    lv_timer_t *caret_timer;
    bool caret_visible;
    bool table_tools_open, table_click_pending;
    uint32_t table_click_tick;
    int32_t table_click_cell;
    lv_obj_t *formula_input, *formula_preview;
    char find_query[256];
    int32_t link_first, link_last;
    int32_t formula_first, formula_last;
    bool dragging, reveal, transition, window_moving;
    POINT window_drag_origin, window_drag_position;
    int32_t goal_x;
    wchar_t surrogate;
} VerseApp;

lv_obj_t *shell_panel(lv_obj_t *parent, int32_t width, int32_t height);
void shell_fill(lv_obj_t *obj, uint32_t color, int radius);
void shell_lift(lv_obj_t *obj, const VerseTheme *theme, int width);
lv_obj_t *shell_label(lv_obj_t *parent, const char *text,
                      const lv_font_t *font, uint32_t color);
lv_obj_t *shell_button(lv_obj_t *parent, Command action, int width, int height);
void shell_tooltip(lv_obj_t *obj, const char *text);
void show_menu(VerseApp *app);
bool menu_wheel(VerseApp *app, int x, int y, int delta);
Command menu_shortcut(WPARAM key, bool shift);
void change_paragraph(VerseApp *app, Command action);

void load_fonts(FontStore *store);
void release_fonts(FontStore *store);
void show_shell(VerseApp *app);
void show_content(VerseApp *app);
void source_commit(VerseApp *app, const char *utf8);
bool copy_text(HWND window, const char *text, int size);
bool paste_text(HWND window, char *value);
void paper_render(VerseApp *app);
void paper_blink_start(VerseApp *app);
void paper_blink_stop(VerseApp *app);
void paper_blink_reset(VerseApp *app);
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
void find_command(VerseApp *app, Command command);
const AetherMdInline *format_model(VerseApp *app);
AetherMdFormatState format_state(VerseApp *app);
AetherMdStyle inline_style(Command action);
void format_button_state(VerseApp *app, lv_obj_t *button, bool enabled, bool active);
bool format_command(VerseApp *app, Command command);
void update_status(VerseApp *app);
void document_page(VerseApp *app, lv_obj_t *frame);
const char *inline_format_icon(Command action);
int32_t editor_toolbar_height(const VerseApp *app, int32_t available);
void editor_toolbar(VerseApp *app, lv_obj_t *parent, int32_t available);
void editor_toolbar_update(VerseApp *app);
lv_obj_t *table_control_at(const VerseApp *app, int32_t position);
void table_toolbar_update(VerseApp *app);
lv_obj_t *toolbar_dialog_box(VerseApp *app, int32_t width, int32_t height);
lv_obj_t *toolbar_dialog_input(const VerseApp *app);
bool toolbar_dialog_focus(VerseApp *app, lv_obj_t *const *controls, size_t count);
bool toolbar_dialog_tab(VerseApp *app, bool reverse);
void close_toolbar_dialog(VerseApp *app);
void commit_toolbar_dialog(VerseApp *app);
void open_table_picker(VerseApp *app);
bool open_link_dialog(VerseApp *app);
bool open_image_dialog(VerseApp *app);
bool open_formula_dialog(VerseApp *app);
bool formula_dialog_open(VerseApp *app, int32_t first, int32_t last);
void formula_dialog_commit(VerseApp *app);
void toolbar_dialog_paste(VerseApp *app);
void queue_command(VerseApp *app, Command command);
bool bind_window(VerseApp *app);
LRESULT window_print_client(VerseApp *app, HWND window, UINT msg,
                           WPARAM key, LPARAM data);
void handle_files(VerseApp *app, Command command);
bool export_markdown(VerseApp *app);
void complete_files(VerseApp *app);
Command quick_picker(const VerseApp *app);
void show_file_details(const VerseApp *app, Command command);
void create_tab(VerseApp *app, const char *name, const char *text, Mode mode);
#endif
