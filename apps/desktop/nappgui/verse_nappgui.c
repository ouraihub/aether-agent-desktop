#include <nappgui.h>

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "verse_application.h"

typedef struct _verse_app_t VerseApp;

struct _verse_app_t
{
    Window *window;
    Edit *editor;
    Label *status;
    char editor_text[AETHER_MARKDOWN_BYTES];
    VerseApplication application;
    AetherMarkdownStorageRequest request;
};

static void i_update_status(VerseApp *app)
{
    char status[128];
    VerseApplicationDocument *document =
        verse_application_active(&app->application);
    if (!document || snprintf(status, sizeof(status), "%s · %d 字符 · %u 词",
                 aether_markdown_document_dirty(&document->markdown) ? "未保存" : "已保存",
                 aether_markdown_document_length(
                     aether_markdown_document_text(&document->markdown)),
                 aether_markdown_document_word_count(
                     aether_markdown_document_text(&document->markdown))) < 0) {
        label_text(app->status, "状态不可用");
        return;
    }
    label_text(app->status, status);
}

static void i_set_editor_text(VerseApp *app)
{
    VerseApplicationDocument *document =
        verse_application_active(&app->application);
    const char *text = document
        ? aether_markdown_document_text(&document->markdown) : "";
    size_t length = strlen(text);
    if (length >= sizeof(app->editor_text)) {
        label_text(app->status, "文档超出编辑器限制");
        return;
    }
    memcpy(app->editor_text, text, length + 1U);
    edit_text(app->editor, app->editor_text);
}

static void i_change(VerseApp *app, Event *event)
{
    const char_t *text = edit_get_text(app->editor);
    (void)event;
    if (verse_application_edit(&app->application, text,
                               aether_markdown_document_length(text))) {
        i_update_status(app);
    }
    unref(event);
}

static const char_t *i_storage_message(AetherMarkdownStorageResult result)
{
    switch (result) {
        case AETHER_MARKDOWN_DONE: return "文件操作完成";
        case AETHER_MARKDOWN_CONFLICT: return "文件已在外部修改，未覆盖";
        case AETHER_MARKDOWN_IO_ERROR: return "文件读写失败";
        case AETHER_MARKDOWN_INVALID_TEXT: return "文件不是受支持的 UTF-8 Markdown";
        case AETHER_MARKDOWN_LIMIT: return "文件或路径超出当前限制";
        default: return "文件操作不受支持";
    }
}

static Panel *i_editor_panel(VerseApp *app);

static void i_file(VerseApp *app, Event *event)
{
    Button *button = event_sender(event, Button);
    uint32_t tag = button_get_tag(button);
    static const char_t *const filters[] = {"Markdown", "*.md;*.markdown"};
    const char_t *selected = NULL;
    bool path_ready = false;
    AetherMarkdownStorageRequest *request = &app->request;
    VerseApplicationDocument *active =
        verse_application_active(&app->application);
    AetherMarkdownStorageResult result = AETHER_MARKDOWN_DONE;
    bool changed = false;

    if (tag == 1) {
        request->operation = AETHER_MARKDOWN_LOAD;
        selected = comwin_open_file(app->window, "打开 Markdown", filters, 2,
                                    NULL, NULL);
    } else if (tag == 2) {
        request->operation = AETHER_MARKDOWN_SAVE;
        if (active && active->markdown.path[0]) {
            memcpy(request->path, active->markdown.path, sizeof(request->path));
            path_ready = true;
        } else {
            selected = comwin_save_file(app->window, "保存 Markdown", filters, 2,
                                        NULL, NULL);
        }
    } else {
        request->operation = AETHER_MARKDOWN_SAVE;
        selected = comwin_save_file(app->window, "另存为 Markdown", filters, 2,
                                    NULL, NULL);
    }

    if (selected || path_ready) {
        if (selected) {
            size_t length = strlen(selected);
            if (length >= AETHER_MARKDOWN_PATH || !MultiByteToWideChar(
                    CP_UTF8, MB_ERR_INVALID_CHARS, selected, -1,
                    request->path, AETHER_MARKDOWN_PATH)) {
                result = AETHER_MARKDOWN_LIMIT;
            }
        }
        if (result == AETHER_MARKDOWN_DONE &&
            request->operation == AETHER_MARKDOWN_LOAD) {
            result = aether_markdown_storage_execute(request);
            if (result == AETHER_MARKDOWN_DONE) {
                if (!verse_application_open_result(
                        &app->application, request)) {
                    result = AETHER_MARKDOWN_LIMIT;
                } else {
                    window_panel(app->window, i_editor_panel(app));
                    i_set_editor_text(app);
                    changed = true;
                }
            }
        } else {
            wchar_t target[AETHER_MARKDOWN_PATH];
            memcpy(target, request->path, sizeof(target));
            if (!verse_application_prepare_save(
                    &app->application, target, request)) {
                result = AETHER_MARKDOWN_LIMIT;
            } else {
                result = aether_markdown_storage_execute(request);
                if (result == AETHER_MARKDOWN_DONE) {
                    changed = verse_application_finish_save(
                        &app->application, request);
                    if (!changed) {
                        result = AETHER_MARKDOWN_IO_ERROR;
                    }
                }
            }
        }
    }
    if ((selected || path_ready) && result != AETHER_MARKDOWN_DONE) {
        label_text(app->status, i_storage_message(result));
    } else if (changed) {
        i_update_status(app);
    }
    unref(event);
}

static void i_history(VerseApp *app, Event *event)
{
    Button *button = event_sender(event, Button);
    int direction = button_get_tag(button) == 1 ? -1 : 1;
    if (verse_application_history(&app->application, direction)) {
        i_set_editor_text(app);
        i_update_status(app);
    }
    unref(event);
}

static Panel *i_panel(VerseApp *app)
{
    Layout *root = layout_create(1, 2);
    Layout *toolbar = layout_create(1, 1);
    Layout *workspace = layout_create(2, 1);
    Layout *sidebar = layout_create(1, 5);
    Layout *welcome = layout_create(1, 6);
    Layout *actions = layout_create(1, 4);
    Panel *panel = panel_create();
    Panel *top = panel_create();
    Panel *body = panel_create();
    Panel *files = panel_create();
    Panel *page = panel_create();
    Panel *card = panel_create();
    Button *open = button_push();
    Button *new_note = button_push();
    Button *open_folder = button_push();
    Button *template = button_push();
    Label *toolbar_text = label_create();
    Label *heading = label_create();
    Label *search = label_create();
    Label *folder = label_create();
    Label *design = label_create();
    Label *tasks = label_create();
    Label *emblem = label_create();
    Label *name = label_create();
    Label *subtitle = label_create();
    Label *recent_heading = label_create();
    Label *recent_empty = label_create();

    label_text(toolbar_text, "☰     ▣     ▤     ⌕     ↪                         ◧     +");
    label_text(heading, "docs");
    label_text(search, "⌕   按文件名搜索...");
    label_text(folder, "›   adr");
    label_text(design, "›   design");
    label_text(tasks, "›   tasks");
    label_text(emblem, "●");
    label_text(name, "Verse");
    label_text(subtitle, "用 Markdown 书写，所见即成文。");
    label_text(recent_heading, "最近使用");
    label_text(recent_empty, "暂无最近使用的文档");
    label_font(name, font_system(42, 0));
    label_font(subtitle, font_system(16, 0));
    label_font(recent_heading, font_system(12, 0));
    label_color(recent_heading, color_rgb(125, 132, 136));
    button_text(new_note, "＋   新建文档");
    button_text(open, "▤   打开文件");
    button_text(open_folder, "▱   打开文件夹");
    button_text(template, "▦   从模板开始");
    button_width(new_note, 360);
    button_width(open, 360);
    button_width(open_folder, 360);
    button_width(template, 360);
    button_tag(open, 1);

    layout_label(toolbar, toolbar_text, 0, 0);
    layout_label(sidebar, heading, 0, 0);
    layout_label(sidebar, search, 0, 1);
    layout_label(sidebar, folder, 0, 2);
    layout_label(sidebar, design, 0, 3);
    layout_label(sidebar, tasks, 0, 4);
    layout_label(welcome, emblem, 0, 0);
    layout_label(welcome, name, 0, 1);
    layout_label(welcome, subtitle, 0, 2);
    layout_panel(welcome, card, 0, 3);
    layout_label(welcome, recent_heading, 0, 4);
    layout_label(welcome, recent_empty, 0, 5);
    layout_button(actions, new_note, 0, 0);
    layout_button(actions, open, 0, 1);
    layout_button(actions, open_folder, 0, 2);
    layout_button(actions, template, 0, 3);

    panel_layout(top, toolbar);
    panel_layout(files, sidebar);
    panel_layout(card, actions);
    panel_layout(page, welcome);
    layout_panel(workspace, files, 0, 0);
    layout_panel(workspace, page, 1, 0);
    panel_layout(body, workspace);
    layout_panel(root, top, 0, 0);
    layout_panel(root, body, 0, 1);

    layout_bgcolor(root, color_rgb(238, 243, 241));
    layout_bgcolor(toolbar, color_rgb(232, 239, 237));
    layout_bgcolor(sidebar, color_rgb(232, 239, 237));
    layout_bgcolor(welcome, color_rgb(250, 250, 249));
    layout_bgcolor(actions, color_rgb(255, 255, 255));
    layout_hsize(workspace, 0, 264);
    layout_hexpand(workspace, 1);
    layout_vsize(root, 0, 44);
    layout_vexpand(root, 1);
    layout_hmargin(workspace, 0, 12);
    layout_vmargin(welcome, 0, 18);
    layout_vmargin(welcome, 1, 12);
    layout_vmargin(welcome, 2, 20);
    layout_vmargin(welcome, 3, 24);
    layout_vmargin(welcome, 4, 16);
    layout_vmargin(actions, 0, 6);
    layout_vmargin(actions, 1, 6);
    layout_vmargin(actions, 2, 6);
    layout_hsize(actions, 0, 420);
    layout_hexpand(actions, 0);
    layout_margin4(welcome, 24, 80, 24, 80);
    layout_margin4(sidebar, 12, 10, 12, 10);
    layout_margin4(actions, 10, 12, 10, 12);
    layout_halign(welcome, 0, 0, ekCENTER);
    layout_halign(welcome, 0, 1, ekCENTER);
    layout_halign(welcome, 0, 2, ekCENTER);
    layout_halign(welcome, 0, 4, ekLEFT);
    layout_halign(welcome, 0, 5, ekLEFT);
    layout_halign(actions, 0, 0, ekJUSTIFY);
    layout_halign(actions, 0, 1, ekJUSTIFY);
    layout_halign(actions, 0, 2, ekJUSTIFY);
    layout_halign(actions, 0, 3, ekJUSTIFY);
    button_OnClick(open, listener(app, i_file, VerseApp));

    panel_size(panel, s2df(960, 640));
    panel_layout(panel, root);
    app->status = NULL;
    return panel;
}

static Panel *i_editor_panel(VerseApp *app)
{
    Layout *layout = layout_create(1, 3);
    Layout *toolbar = layout_create(5, 1);
    Panel *panel = panel_create();
    Button *open = button_push();
    Button *save = button_push();
    Button *save_as = button_push();
    Button *undo = button_push();
    Button *redo = button_push();
    Edit *editor = edit_multiline();
    Label *status = label_create();

    button_text(open, "打开");
    button_text(save, "保存");
    button_text(save_as, "另存为");
    button_text(undo, "撤销");
    button_text(redo, "重做");
    button_tag(open, 1);
    button_tag(save, 2);
    button_tag(save_as, 3);
    button_tag(undo, 1);
    button_tag(redo, 2);
    layout_button(toolbar, open, 0, 0);
    layout_button(toolbar, save, 1, 0);
    layout_button(toolbar, save_as, 2, 0);
    layout_button(toolbar, undo, 3, 0);
    layout_button(toolbar, redo, 4, 0);
    layout_layout(layout, toolbar, 0, 0);
    layout_edit(layout, editor, 0, 1);
    layout_label(layout, status, 0, 2);
    layout_hsize(layout, 0, 900);
    layout_hexpand(layout, 0);
    layout_vexpand(layout, 1);
    layout_vmargin(layout, 0, 8);
    layout_vmargin(layout, 1, 8);
    layout_margin(layout, 12);
    button_OnClick(open, listener(app, i_file, VerseApp));
    button_OnClick(save, listener(app, i_file, VerseApp));
    button_OnClick(save_as, listener(app, i_file, VerseApp));
    button_OnClick(undo, listener(app, i_history, VerseApp));
    button_OnClick(redo, listener(app, i_history, VerseApp));
    edit_OnChange(editor, listener(app, i_change, VerseApp));
    edit_width(editor, 900);
    edit_height(editor, 600);
    app->editor = editor;
    app->status = status;
    panel_size(panel, s2df(960, 640));
    panel_layout(panel, layout);
    i_update_status(app);
    return panel;
}

static void i_close(VerseApp *app, Event *event)
{
    osapp_finish();
    unref(event);
    unref(app);
}

static VerseApp *i_create(void)
{
    VerseApp *app = heap_new0(VerseApp);
    cassert(verse_application_start(&app->application));
    app->window = window_create(ekWINDOW_STD);
    window_panel(app->window, i_panel(app));
    window_title(app->window, "Verse NAppGUI");
    window_client_size(app->window, s2df(960, 640));
    window_origin(app->window, v2df(0, 0));
    window_OnClose(app->window, listener(app, i_close, VerseApp));
    window_show(app->window);
    return app;
}

static void i_destroy(VerseApp **app)
{
    verse_application_clear(&(*app)->application);
    window_destroy(&(*app)->window);
    heap_delete(app, VerseApp);
}

#include <osapp/osmain.h>
osmain(i_create, i_destroy, "", VerseApp)
