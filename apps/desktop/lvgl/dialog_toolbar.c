#include "shell.h"
#include "icons.h"

#include <commdlg.h>
#include <stdio.h>
#include <string.h>

static lv_obj_t *field(lv_obj_t *parent, const char *placeholder, int y)
{
    lv_obj_t *input = lv_textarea_create(parent);
    lv_obj_set_size(input, 300, 30);
    lv_obj_set_pos(input, 90, y);
    lv_textarea_set_one_line(input, true);
    lv_textarea_set_placeholder_text(input, placeholder);
    VerseApp *app = lv_obj_get_user_data(lv_obj_get_screen(parent));
    lv_obj_set_style_text_font(input, app->store.fonts.ui, LV_PART_MAIN);
    lv_obj_set_style_text_font(input, app->store.fonts.ui, LV_PART_TEXTAREA_PLACEHOLDER);
    return input;
}

static void release_dialog_group(lv_event_t *event)
{
    lv_group_t *group = lv_event_get_user_data(event);
    for (lv_indev_t *device = lv_indev_get_next(NULL); device;
         device = lv_indev_get_next(device)) {
        if (lv_indev_get_group(device) == group) {
            lv_indev_set_group(device, lv_group_get_default());
        }
    }
    lv_group_delete(group);
}

bool toolbar_dialog_focus(VerseApp *app, lv_obj_t *const *controls, size_t count)
{
    lv_indev_t *keypad = lv_windows_acquire_keypad_indev(lv_display_get_default());
    lv_group_t *group = keypad ? lv_group_create() : NULL;
    if (!group) {
        return false;
    }
    if (!lv_obj_add_event_cb(app->dialog_overlay, release_dialog_group,
                            LV_EVENT_DELETE, group)) {
        lv_group_delete(group);
        return false;
    }
    /* A modal keypad group prevents Tab from focusing a document control. */
    lv_indev_set_group(keypad, group);
    app->dialog_control_count = count > 5 ? 5 : count;
    for (size_t i = 0; i < app->dialog_control_count; ++i) {
        app->dialog_controls[i] = controls[i];
        lv_group_add_obj(group, controls[i]);
    }
    lv_group_focus_obj(app->dialog_controls[0]);
    return true;
}

lv_obj_t *toolbar_dialog_input(const VerseApp *app)
{
    if (!app->dialog_overlay) {
        return NULL;
    }
    lv_indev_t *keypad = lv_windows_acquire_keypad_indev(lv_display_get_default());
    lv_group_t *group = keypad ? lv_indev_get_group(keypad) : NULL;
    lv_obj_t *field = group ? lv_group_get_focused(group) : NULL;
    if (!field || !lv_obj_has_class(field, &lv_textarea_class)) {
        return NULL;
    }
    for (lv_obj_t *parent = lv_obj_get_parent(field); parent;
         parent = lv_obj_get_parent(parent)) {
        if (parent == app->dialog_overlay) {
            return field;
        }
    }
    return NULL;
}

void toolbar_dialog_paste(VerseApp *app)
{
    lv_obj_t *input = toolbar_dialog_input(app);
    if (input) {
        char value[AETHER_MARKDOWN_BYTES];
        if (paste_text(app->window, value)) {
            lv_textarea_add_text(input, value);
        } else if (app->status) {
            lv_label_set_text(app->status, "无法粘贴，请检查格式和长度");
        }
    }
}

void close_toolbar_dialog(VerseApp *app)
{
    if (!app->dialog_overlay) {
        return;
    }
    if (app->formula_preview) {
        lv_obj_delete(lv_obj_get_parent(app->formula_preview));
        app->formula_preview = NULL;
        app->preview = true;
    }
    lv_obj_delete(app->dialog_overlay);
    app->dialog_overlay = NULL;
    app->link_dialog = app->link_address = app->link_text = app->link_title = NULL;
    app->image_dialog = app->image_source = app->image_alt = NULL;
    app->formula_input = NULL;
    app->dialog_control_count = 0;
    if (app->editor) {
        lv_group_focus_obj(app->editor);
    }
}

static void dialog_action(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_current_target(event);
    Command action = (Command)(uintptr_t)lv_obj_get_user_data(button);
    queue_command(app, action);
}

static lv_obj_t *action_button(VerseApp *app, lv_obj_t *dialog, int x, int y,
                              bool primary)
{
    lv_obj_t *button = lv_button_create(dialog);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, 70, 32);
    lv_obj_set_style_radius(button, 7, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(app->theme.paper), 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(app->theme.line), 0);
    lv_obj_set_clickable(button, true);
    lv_obj_set_style_bg_color(button, lv_color_hex(app->theme.accent_soft),
                              LV_STATE_HOVERED);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_HOVERED);
    lv_obj_set_click_focusable(button, false);
    lv_obj_set_pos(button, x, y);
    if (primary) {
        shell_fill(button, app->theme.accent, 7);
    }
    shell_label(button, primary ? "插入" : "取消", app->store.fonts.ui,
                primary ? app->theme.accent_ink : app->theme.ink);
    lv_obj_set_style_outline_width(button, 2, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_pad(button, 1, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(button, lv_color_hex(app->theme.accent),
                                   LV_STATE_FOCUS_KEY);
    lv_obj_set_user_data(button, (void *)(uintptr_t)(primary ?
                         COMMIT_TOOLBAR_DIALOG : DISMISS));
    lv_obj_add_event_cb(button, dialog_action, LV_EVENT_CLICKED, app);
    return button;
}

bool toolbar_dialog_tab(VerseApp *app, bool reverse)
{
    if (!app || !app->dialog_overlay) {
        return false;
    }
    lv_indev_t *keypad = lv_windows_acquire_keypad_indev(
        lv_display_get_default());
    lv_group_t *group = keypad ? lv_indev_get_group(keypad) : NULL;
    if (!group || !app->dialog_control_count) {
        return false;
    }
    lv_obj_t *current = lv_group_get_focused(group);
    size_t index = 0;
    while (index < app->dialog_control_count &&
           app->dialog_controls[index] != current) {
        ++index;
    }
    if (index == app->dialog_control_count) {
        return false;
    }
    do {
        index = reverse ? (index + app->dialog_control_count - 1) %
            app->dialog_control_count : (index + 1) % app->dialog_control_count;
    } while (app->dialog_controls[index] != current &&
             lv_obj_has_state(app->dialog_controls[index], LV_STATE_DISABLED));
    lv_group_focus_obj(app->dialog_controls[index]);
    return true;
}

static bool selection(VerseApp *app, int32_t *first, int32_t *last)
{
    if (!app->tab || !app->tab->note) {
        return false;
    }
    if (!app->editor) {
        AetherMarkdownRevision *revision = &app->tab->note->history[
            app->tab->note->index];
        if (revision->anchor == revision->cursor) {
            return false;
        }
        *first = LV_MIN(revision->anchor, revision->cursor);
        *last = LV_MAX(revision->anchor, revision->cursor);
        return true;
    }
    lv_obj_t *label = lv_textarea_get_label(app->editor);
    uint32_t a = lv_label_get_text_selection_start(label);
    uint32_t b = lv_label_get_text_selection_end(label);
    if (a == b || a == LV_LABEL_TEXT_SELECTION_OFF ||
        b == LV_LABEL_TEXT_SELECTION_OFF) {
        return false;
    }
    *first = (int32_t)LV_MIN(a, b);
    *last = (int32_t)LV_MAX(a, b);
    return true;
}

static bool append_escaped(char *output, size_t capacity, size_t *used,
                           const char *text, const char *special)
{
    for (; *text; ++text) {
        if (strchr(special, *text)) {
            if (*used + 1 >= capacity) return false;
            output[(*used)++] = '\\';
        }
        if (*used + 1 >= capacity) return false;
        output[(*used)++] = *text;
    }
    return true;
}

static bool build_link(char *output, size_t capacity, const char *label,
                       const char *address, const char *title)
{
    size_t used = 0;
    if (!append_escaped(output, capacity, &used, "[", "") ||
        !append_escaped(output, capacity, &used, label, "\\[]") ||
        !append_escaped(output, capacity, &used, "](", "") ||
        !append_escaped(output, capacity, &used, address, "\\()")) {
        return false;
    }
    if (title[0] && (!append_escaped(output, capacity, &used, " \"", "") ||
                     !append_escaped(output, capacity, &used, title, "\\\"()") ||
                     !append_escaped(output, capacity, &used, "\"", ""))) {
        return false;
    }
    if (!append_escaped(output, capacity, &used, ")", "")) return false;
    output[used] = 0;
    return true;
}

static bool build_image(char *output, size_t capacity, const char *alt,
                        const char *source)
{
    size_t used = 0;
    if (!append_escaped(output, capacity, &used, "![", "") ||
        !append_escaped(output, capacity, &used, alt, "\\[]") ||
        !append_escaped(output, capacity, &used, "](", "") ||
        !append_escaped(output, capacity, &used, source, "\\()") ||
        !append_escaped(output, capacity, &used, ")", "")) {
        return false;
    }
    output[used] = 0;
    return true;
}

static void commit_link(VerseApp *app)
{
    const char *address = lv_textarea_get_text(app->link_address);
    const char *label = lv_textarea_get_text(app->link_text);
    const char *title = lv_textarea_get_text(app->link_title);
    char value[AETHER_MARKDOWN_BYTES];
    if (!address[strspn(address, " \t")]) {
        lv_group_focus_obj(app->link_address);
        return;
    }
    if (!build_link(value, sizeof(value), label[0] ? label : address,
                    address, title)) {
        if (app->status) {
            lv_label_set_text(app->status, "链接超出文档容量");
        }
        return;
    }
    if (verse_application_replace(&app->application, app->link_first,
                                  app->link_last, value,
                                  app->link_first +
                                  aether_markdown_document_length(value))) {
        close_toolbar_dialog(app);
        app->refresh = true;
    } else if (app->status) {
        lv_label_set_text(app->status, "链接超出文档容量");
    }
}

static void commit_image(VerseApp *app)
{
    const char *source = lv_textarea_get_text(app->image_source);
    const char *alt = lv_textarea_get_text(app->image_alt);
    char value[AETHER_MARKDOWN_BYTES];
    if (!source[0] || !alt[0] ||
        !build_image(value, sizeof(value), alt, source)) {
        if (app->status) {
            lv_label_set_text(app->status, "请填写图片来源和替代文字");
        }
        return;
    }
    if (verse_application_replace(&app->application, app->link_first,
                                  app->link_last, value,
                                  app->link_first +
                                  aether_markdown_document_length(value))) {
        close_toolbar_dialog(app);
        app->refresh = true;
    }
}

void commit_toolbar_dialog(VerseApp *app)
{
    if (app->link_dialog) {
        commit_link(app);
    } else if (app->formula_input) {
        formula_dialog_commit(app);
    } else if (app->image_dialog) {
        commit_image(app);
    }
}

lv_obj_t *toolbar_dialog_box(VerseApp *app, int32_t width, int32_t height)
{
    app->dialog_overlay = shell_panel(app->screen, LV_PCT(100), LV_PCT(100));
    lv_obj_set_clickable(app->dialog_overlay, true);
    lv_obj_set_style_bg_color(app->dialog_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(app->dialog_overlay, LV_OPA_20, 0);
    lv_obj_t *box = shell_panel(app->dialog_overlay, width, height);
    lv_obj_set_pos(box, (app->width - width) / 2, (app->height - height) / 2);
    shell_fill(box, app->theme.paper, 14);
    shell_lift(box, &app->theme, 18);
    lv_obj_set_user_data(box, app);
    return box;
}

static lv_obj_t *link_field(VerseApp *app, int y, const char *name,
                            const char *placeholder)
{
    lv_obj_t *box = app->link_dialog;
    lv_obj_t *label = shell_label(box, name, app->store.fonts.ui,
                                  app->theme.soft);
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, 20, y + 7);
    lv_obj_t *input = field(box, placeholder, y);
    lv_obj_set_pos(input, 114, y);
    lv_obj_set_size(input, 326, 30);
    lv_obj_set_scrollbar_mode(input, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_text_color(input, lv_color_hex(app->theme.ink), 0);
    lv_obj_set_style_text_color(input, lv_color_hex(app->theme.muted),
                                LV_PART_TEXTAREA_PLACEHOLDER);
    shell_fill(input, app->theme.paper, 8);
    lv_obj_set_style_pad_all(input, 7, 0);
    lv_obj_set_style_border_width(input, 1, 0);
    lv_obj_set_style_border_color(input, lv_color_hex(app->theme.line), 0);
    lv_obj_set_style_border_color(input, lv_color_hex(app->theme.accent),
                                  LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(input, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(input, lv_color_hex(app->theme.accent_soft),
                                   LV_STATE_FOCUSED);
    return input;
}

static void link_address_changed(lv_event_t *event)
{
    lv_obj_t *input = lv_event_get_current_target(event);
    lv_obj_t *insert = lv_event_get_user_data(event);
    const char *address = lv_textarea_get_text(input);
    lv_obj_set_disabled(insert, !address[strspn(address, " \t")]);
}

static void edit_range(VerseApp *app, int32_t *first, int32_t *last)
{
    if (!selection(app, first, last)) {
        const AetherMarkdownDocument *note = app->tab->note;
        *first = app->editor ? (int32_t)lv_textarea_get_cursor_pos(app->editor) :
            note->history[note->index].cursor;
        *last = *first;
    }
}

bool open_link_dialog(VerseApp *app)
{
    enum { WIDTH = 460, HEIGHT = 248 };
    close_toolbar_dialog(app);
    edit_range(app, &app->link_first, &app->link_last);
    lv_obj_t *box = toolbar_dialog_box(app, WIDTH, HEIGHT);
    app->link_dialog = box;
    shell_fill(box, app->theme.raised, 16);
    lv_obj_t *title = shell_label(box, "超链接", app->store.fonts.bold,
                                 app->theme.ink);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 20, 18);
    lv_obj_t *close = shell_button(box, DISMISS, 28, 28);
    lv_obj_align(close, LV_ALIGN_TOP_RIGHT, -12, 12);
    (void)verse_icon(close, "window-close", app->theme.soft);
    app->link_address = link_field(app, 58, "地址",
                                  "https://… / ./notes.md / #heading");
    app->link_text = link_field(app, 98, "文字", "显示在文档中的文字");
    app->link_title = link_field(app, 138, "标题", "可选，鼠标悬停时显示");
    if (app->link_first != app->link_last) {
        const char *text = aether_markdown_document_text(app->tab->note);
        size_t start = aether_markdown_document_offset(text, app->link_first);
        size_t end = aether_markdown_document_offset(text, app->link_last);
        char selected[AETHER_MARKDOWN_BYTES];
        memcpy(selected, text + start, end - start);
        for (size_t i = 0; i < end - start; ++i) {
            if (selected[i] == '\n') {
                selected[i] = ' ';
            }
        }
        selected[end - start] = '\0';
        lv_textarea_set_text(app->link_text, selected);
    }
    lv_obj_t *rule = shell_panel(box, WIDTH, 1);
    lv_obj_set_pos(rule, 0, 188);
    shell_fill(rule, app->theme.line, 0);
    lv_obj_t *cancel = action_button(app, box, 300, 201, false);
    lv_obj_t *commit = action_button(app, box, 374, 201, true);
    lv_obj_set_style_bg_opa(commit, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_set_disabled(commit, true);
    lv_obj_t *controls[] = {app->link_address, app->link_text, app->link_title,
                            cancel, commit};
    if (!lv_obj_add_event_cb(app->link_address, link_address_changed,
                            LV_EVENT_VALUE_CHANGED, commit) ||
        !toolbar_dialog_focus(app, controls,
                              sizeof(controls) / sizeof(controls[0]))) {
        close_toolbar_dialog(app);
        return false;
    }
    return true;
}

static void pick_image_file(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    wchar_t path[AETHER_MARKDOWN_PATH] = {0};
    OPENFILENAMEW dialog = {0};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = app->window;
    dialog.lpstrFile = path;
    dialog.nMaxFile = AETHER_MARKDOWN_PATH;
    dialog.lpstrFilter = L"Images\0*.png;*.jpg;*.jpeg;*.gif;*.webp\0";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&dialog)) {
        char utf8[AETHER_MARKDOWN_PATH * 4];
        if (WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof(utf8),
                                NULL, NULL)) {
            lv_textarea_set_text(app->image_source, utf8);
        }
    }
}

bool open_image_dialog(VerseApp *app)
{
    close_toolbar_dialog(app);
    edit_range(app, &app->link_first, &app->link_last);
    app->image_dialog = toolbar_dialog_box(app, 460, 240);
    lv_obj_t *title = shell_label(app->image_dialog, "插入图片",
                                  app->store.fonts.bold, app->theme.ink);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 24, 18);
    lv_obj_t *source_label = shell_label(app->image_dialog, "来源",
                                         app->store.fonts.ui, app->theme.soft);
    lv_obj_align(source_label, LV_ALIGN_TOP_LEFT, 24, 66);
    lv_obj_t *alt_label = shell_label(app->image_dialog, "描述",
                                      app->store.fonts.ui, app->theme.soft);
    lv_obj_align(alt_label, LV_ALIGN_TOP_LEFT, 24, 116);
    app->image_source = field(app->image_dialog, "图片路径或网址", 48);
    app->image_alt = field(app->image_dialog, "图片无法显示时的替代文字", 98);
    lv_obj_set_pos(app->image_source, 138, 48);
    lv_obj_set_pos(app->image_alt, 138, 98);
    lv_obj_set_style_bg_color(app->image_source,
                              lv_color_hex(app->theme.paper), 0);
    lv_obj_set_style_bg_color(app->image_alt,
                              lv_color_hex(app->theme.paper), 0);
    lv_obj_t *hint = shell_label(app->image_dialog,
        "也可以直接把图片粘贴或拖入文档。", app->store.fonts.ui,
        app->theme.muted);
    lv_obj_align(hint, LV_ALIGN_TOP_LEFT, 24, 148);
    lv_obj_t *rule = shell_panel(app->image_dialog, 460, 1);
    lv_obj_set_pos(rule, 0, 182);
    shell_fill(rule, app->theme.line, 0);
    lv_obj_t *choose = shell_button(app->image_dialog, UNAVAILABLE, 138, 32);
    lv_obj_set_pos(choose, 24, 194);
    (void)verse_icon(choose, "folder-open", app->theme.soft);
    lv_obj_add_event_cb(choose, pick_image_file, LV_EVENT_CLICKED, app);
    lv_obj_t *choose_label = shell_label(choose, "选择文件…",
                                         app->store.fonts.ui, app->theme.soft);
    lv_obj_align(choose_label, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_t *cancel = action_button(app, app->image_dialog, 304, 194, false);
    lv_obj_t *commit = action_button(app, app->image_dialog, 384, 194, true);
    lv_obj_t *controls[] = {app->image_source, app->image_alt, cancel, commit};
    if (!toolbar_dialog_focus(app, controls, sizeof(controls) / sizeof(controls[0]))) {
        close_toolbar_dialog(app);
        return false;
    }
    return true;
}

bool open_formula_dialog(VerseApp *app)
{
    int32_t first;
    int32_t last;
    edit_range(app, &first, &last);
    return formula_dialog_open(app, first, last);
}
