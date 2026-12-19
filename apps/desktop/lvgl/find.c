#include "shell.h"

#include <stdio.h>
#include <string.h>

static void find_input_event(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    if (lv_event_get_code(event) == LV_EVENT_READY) {
        queue_command(app, FIND_NEXT);
    }
}

static void set_editor_match(VerseApp *app, int32_t first, int32_t last)
{
    lv_obj_t *label = lv_textarea_get_label(app->editor);
    lv_textarea_set_cursor_pos(app->editor, last);
    lv_label_set_text_selection_start(label, (uint32_t)first);
    lv_label_set_text_selection_end(label, (uint32_t)last);
    app->anchor = first;
    lv_textarea_set_cursor_pos(app->editor, last);
    lv_obj_scroll_to_view(app->editor, LV_ANIM_OFF);
}

static void set_paper_match(VerseApp *app, int32_t first, int32_t last)
{
    AetherMarkdownDocument *note = app->tab->note;
    AetherMarkdownRevision *revision = &note->history[note->index];
    revision->anchor = first;
    revision->cursor = last;
    app->tab->selected_from = (uint32_t)first;
    app->tab->selected_to = (uint32_t)last;
    app->reveal = true;
    paper_reveal(app);
    lv_obj_invalidate(app->document);
}

static bool run_find(VerseApp *app, bool forward)
{
    int32_t first;
    int32_t last;
    int32_t from = 0;
    AetherMarkdownDocument *note;
    if (!app->tab || !app->find_input) {
        return false;
    }
    note = app->tab->note;
    lv_textarea_get_text(app->find_input);
    (void)snprintf(app->find_query, sizeof(app->find_query), "%s",
                   lv_textarea_get_text(app->find_input));
    if (!app->find_query[0]) {
        return false;
    }
    if (note->history[note->index].cursor != note->history[note->index].anchor) {
        from = forward ? note->history[note->index].cursor :
                        note->history[note->index].anchor;
    } else {
        from = note->history[note->index].cursor;
    }
    if (!verse_application_find(&app->application, app->find_query, from,
                                forward, &first, &last)) {
        if (app->status) {
            lv_label_set_text(app->status, "未找到匹配文本");
        }
        return false;
    }
    if (app->editor) {
        set_editor_match(app, first, last);
    } else if (app->document) {
        set_paper_match(app, first, last);
    }
    return true;
}

void find_command(VerseApp *app, Command command)
{
    if (command == FIND_CLOSE) {
        if (app->find_bar) {
            lv_obj_set_hidden(app->find_bar, true);
        }
        return;
    }
    if (command == FIND) {
        if (!app->find_bar) {
            app->find_bar = shell_panel(app->screen, 420, 40);
            lv_obj_set_pos(app->find_bar, 300, 48);
            shell_fill(app->find_bar, app->theme.raised, 8);
            shell_lift(app->find_bar, &app->theme, 10);
            app->find_input = lv_textarea_create(app->find_bar);
            lv_obj_set_size(app->find_input, 270, 30);
            lv_obj_set_pos(app->find_input, 5, 5);
            lv_textarea_set_one_line(app->find_input, true);
            lv_textarea_set_text(app->find_input, app->find_query);
            lv_obj_add_event_cb(app->find_input, find_input_event,
                                LV_EVENT_READY, app);
            lv_obj_t *previous = shell_button(app->find_bar, FIND_PREVIOUS,
                                               42, 30);
            lv_obj_set_pos(previous, 280, 5);
            shell_label(previous, "‹", app->store.fonts.body, app->theme.ink);
            lv_obj_t *next = shell_button(app->find_bar, FIND_NEXT, 42, 30);
            lv_obj_set_pos(next, 325, 5);
            shell_label(next, "›", app->store.fonts.body, app->theme.ink);
            lv_obj_t *close = shell_button(app->find_bar, FIND_CLOSE, 42, 30);
            lv_obj_set_pos(close, 370, 5);
            shell_label(close, "×", app->store.fonts.body, app->theme.ink);
        } else {
            lv_obj_set_hidden(app->find_bar, false);
        }
        lv_group_focus_obj(app->find_input);
        return;
    }
    if (command == FIND_NEXT || command == FIND_PREVIOUS) {
        (void)run_find(app, command == FIND_NEXT);
    }
}
