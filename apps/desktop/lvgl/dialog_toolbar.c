#include "shell.h"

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
    for (size_t i = 0; i < count; ++i) {
        lv_group_add_obj(group, controls[i]);
    }
    lv_group_focus_obj(controls[0]);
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

void close_toolbar_dialog(VerseApp *app)
{
    if (!app->dialog_overlay) {
        return;
    }
    lv_obj_delete(app->dialog_overlay);
    app->dialog_overlay = NULL;
    app->link_dialog = app->link_address = app->link_text = app->link_title = NULL;
    app->formula_dialog = app->formula_input = NULL;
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
    if (!group) {
        return false;
    }
    if (reverse) {
        lv_group_focus_prev(group);
    } else {
        lv_group_focus_next(group);
    }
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

static void commit_link(VerseApp *app)
{
    const char *address = lv_textarea_get_text(app->link_address);
    const char *label = lv_textarea_get_text(app->link_text);
    const char *title = lv_textarea_get_text(app->link_title);
    char value[AETHER_MARKDOWN_BYTES];
    int written = title[0]
        ? snprintf(value, sizeof(value), "[%s](%s \"%s\")", label, address,
                   title)
        : snprintf(value, sizeof(value), "[%s](%s)", label, address);
    if (written < 0 || (size_t)written >= sizeof(value) || !address[0] ||
        !label[0]) {
        if (app->status) {
            lv_label_set_text(app->status, "请填写链接地址和显示文字");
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

static void commit_formula(VerseApp *app)
{
    const char *formula = lv_textarea_get_text(app->formula_input);
    const char *text = aether_markdown_document_text(app->tab->note);
    size_t start = aether_markdown_document_offset(text, app->formula_first);
    size_t end = aether_markdown_document_offset(text, app->formula_last);
    /* Keep each fence on its own line even at a mid-line caret or selection. */
    const char *prefix = start && text[start - 1] != '\n' ? "\n" : "";
    const char *suffix = text[end] && text[end] != '\n' ? "\n" : "";
    char value[AETHER_MARKDOWN_BYTES];
    int written = snprintf(value, sizeof(value), "%s$$\n%s\n$$%s",
                           prefix, formula, suffix);
    if (!formula[0] || written < 0 || (size_t)written >= sizeof(value)) {
        if (app->status) {
            lv_label_set_text(app->status, "请输入有效公式");
        }
        return;
    }
    if (verse_application_replace(&app->application, app->formula_first,
                                  app->formula_last, value,
                                  app->formula_first +
                                  aether_markdown_document_length(value))) {
        close_toolbar_dialog(app);
        app->refresh = true;
    }
}

void commit_toolbar_dialog(VerseApp *app)
{
    if (app->link_dialog) {
        commit_link(app);
    } else if (app->formula_dialog) {
        commit_formula(app);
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

bool open_link_dialog(VerseApp *app)
{
    int32_t first;
    int32_t last;
    if (!selection(app, &first, &last)) {
        return false;
    }
    close_toolbar_dialog(app);
    app->link_first = first;
    app->link_last = last;
    app->link_dialog = toolbar_dialog_box(app, 430, 250);
    lv_obj_t *title = shell_label(app->link_dialog, "插入超链接",
                                 app->store.fonts.bold, app->theme.ink);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 24, 18);
    app->link_address = field(app->link_dialog,
                              "https://… / ./notes.md / #heading", 60);
    app->link_text = field(app->link_dialog, "显示文字", 100);
    app->link_title = field(app->link_dialog, "标题（可选）", 140);
    const char *text = aether_markdown_document_text(app->tab->note);
    size_t start = aether_markdown_document_offset(text, first);
    size_t end = aether_markdown_document_offset(text, last);
    char selected[AETHER_MARKDOWN_BYTES];
    size_t length = end - start;
    if (length >= sizeof(selected)) {
        length = sizeof(selected) - 1;
    }
    memcpy(selected, text + start, length);
    selected[length] = 0;
    lv_textarea_set_text(app->link_text, selected);
    lv_obj_t *cancel = action_button(app, app->link_dialog, 246, 198, false);
    lv_obj_t *commit = action_button(app, app->link_dialog, 326, 198, true);
    lv_obj_t *controls[] = {app->link_address, app->link_text, app->link_title,
                            cancel, commit};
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
    if (!selection(app, &first, &last)) {
        const AetherMarkdownDocument *note = app->tab->note;
        first = app->editor ? (int32_t)lv_textarea_get_cursor_pos(app->editor) :
            note->history[note->index].cursor;
        last = first;
    }
    close_toolbar_dialog(app);
    app->formula_first = first;
    app->formula_last = last;
    app->formula_dialog = toolbar_dialog_box(app, 430, 220);
    lv_obj_t *title = shell_label(app->formula_dialog, "公式块",
                                 app->store.fonts.bold, app->theme.ink);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 24, 18);
    app->formula_input = field(app->formula_dialog, "LaTeX，例如 E = mc^2", 60);
    lv_obj_set_pos(app->formula_input, 24, 60);
    lv_obj_set_size(app->formula_input, 380, 80);
    lv_textarea_set_one_line(app->formula_input, false);
    lv_obj_t *cancel = action_button(app, app->formula_dialog, 246, 170, false);
    lv_obj_t *commit = action_button(app, app->formula_dialog, 326, 170, true);
    lv_obj_t *controls[] = {app->formula_input, cancel, commit};
    if (!toolbar_dialog_focus(app, controls, sizeof(controls) / sizeof(controls[0]))) {
        close_toolbar_dialog(app);
        return false;
    }
    return true;
}
