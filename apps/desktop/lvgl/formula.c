#include "shell.h"
#include "paper.h"
#include "formula_view.h"

#include <stdio.h>
#include <string.h>

static lv_obj_t *formula_preview_view(lv_obj_t *document, const VerseFonts *fonts,
                                      const VerseTheme *theme, bool active)
{
    lv_obj_t *block = shell_panel(document, LV_PCT(100), LV_SIZE_CONTENT);
    shell_fill(block, theme->paper, 12);
    lv_obj_set_style_border_width(block, active ? 2 : 1, 0);
    lv_obj_set_style_border_color(block,
        lv_color_hex(active ? theme->accent : theme->line), 0);
    lv_obj_set_style_pad_all(block, 12, 0);
    lv_obj_t *view = verse_formula_view(block, fonts, theme);
    if (!view) {
        shell_label(block, "无法创建公式预览", fonts->body, theme->muted);
    }
    return block;
}

static bool is_fence(const char *line, const char *end)
{
    return end - line >= 2 && line[0] == '$' && line[1] == '$' &&
           (end - line == 2 || line[2] == '\n');
}

const char *verse_formula_block(lv_obj_t *document, const char *first,
                                const char *body, const char *end,
                                const VerseInlineView *view)
{
    for (const char *line = body; line < end;) {
        if (is_fence(line, end)) {
            size_t length = (size_t)(line - body);
            if (length && body[length - 1] == '\n') {
                --length;
            }
            lv_obj_t *block = formula_preview_view(document, view->fonts,
                                                   view->theme, false);
            lv_obj_t *preview = lv_obj_get_child(block, 0);
            if (lv_obj_get_user_data(preview)) {
                verse_formula_display(preview, body, length);
            }
            paper_line(block, first, (uint32_t)(line + 2 - first));
            return line + 2 == end ? end : line + 3;
        }
        const char *next = memchr(line, '\n', (size_t)(end - line));
        line = next ? next + 1 : end;
    }
    return NULL;
}

void verse_formula_preview_at(lv_obj_t *document, const VerseInlineView *view,
                              size_t offset, const char *line)
{
    VerseApp *app = view->app;
    if (app->formula_input && !app->formula_preview &&
        offset <= (size_t)(line - view->source)) {
        lv_obj_t *block = formula_preview_view(document, view->fonts,
                                               view->theme, true);
        app->formula_preview = lv_obj_get_child(block, 0);
        if (lv_obj_get_user_data(app->formula_preview)) {
            lv_obj_set_style_max_height(app->formula_preview, app->height / 3, 0);
            lv_obj_set_scroll_dir(app->formula_preview, LV_DIR_ALL);
            const char *source = lv_textarea_get_text(app->formula_input);
            verse_formula_display(app->formula_preview, source, strlen(source));
        }
    }
}

static void position_editor(VerseApp *app, lv_obj_t *box, int32_t width)
{
    if (!app->formula_preview) {
        return;
    }
    lv_obj_t *block = lv_obj_get_parent(app->formula_preview);
    lv_obj_update_layout(app->screen);
    lv_obj_scroll_to_view(block, LV_ANIM_OFF);
    lv_area_t area;
    lv_obj_get_coords(block, &area);
    int32_t x = area.x1 + (lv_area_get_width(&area) - width) / 2;
    int32_t below = area.y2 + 8;
    int32_t above = area.y1 - lv_obj_get_height(box) - 8;
    int32_t bottom = LV_MAX(0, app->height - lv_obj_get_height(box));
    int32_t y = below > bottom && above >= 0 ? above : LV_MIN(below, bottom);
    lv_obj_set_pos(box, LV_CLAMP(0, x, app->width - width), y);
}

static void refresh_preview(lv_timer_t *timer)
{
    VerseApp *app = lv_timer_get_user_data(timer);
    lv_timer_pause(timer);
    if (app->formula_preview && lv_obj_get_user_data(app->formula_preview)) {
        const char *source = lv_textarea_get_text(app->formula_input);
        verse_formula_display(app->formula_preview, source, strlen(source));
        if (app->document) {
            lv_obj_t *box = lv_obj_get_parent(app->formula_input);
            position_editor(app, box, lv_obj_get_width(box));
        }
    }
}

static void preview_changed(lv_event_t *event)
{
    lv_timer_t *timer = lv_event_get_user_data(event);
    lv_timer_reset(timer);
    lv_timer_resume(timer);
}

static void stop_preview(lv_event_t *event)
{
    lv_timer_delete(lv_event_get_user_data(event));
}

static bool watch_preview(VerseApp *app, lv_obj_t *input)
{
    lv_timer_t *timer = lv_timer_create(refresh_preview, 45, app);
    if (!timer) {
        return false;
    }
    lv_timer_pause(timer);
    if (!lv_obj_add_event_cb(input, stop_preview, LV_EVENT_DELETE, timer)) {
        lv_timer_delete(timer);
        return false;
    }
    return lv_obj_add_event_cb(input, preview_changed, LV_EVENT_VALUE_CHANGED,
                               timer) != NULL;
}

void formula_dialog_paste(VerseApp *app)
{
    char value[AETHER_MARKDOWN_BYTES];
    if (paste_text(app->window, value)) {
        lv_textarea_add_text(app->formula_input, value);
    } else if (app->status) {
        lv_label_set_text(app->status, "无法粘贴，请检查格式和长度");
    }
}

bool formula_dialog_open(VerseApp *app, int32_t first, int32_t last)
{
    close_toolbar_dialog(app);
    app->formula_first = first;
    app->formula_last = last;
    int32_t paper_width = app->document ?
        lv_obj_get_content_width(app->document) : app->width;
    int32_t width = LV_MIN(app->width - 24,
                           LV_CLAMP(320, paper_width - 24, 720));
    bool source_only = app->document == NULL;
    lv_obj_t *box = toolbar_dialog_box(app, width, source_only ? 320 : 182);
    lv_obj_set_style_bg_opa(app->dialog_overlay, LV_OPA_TRANSP, 0);
    lv_obj_t *title = shell_label(box, "公式块", app->store.fonts.bold,
                                  app->theme.muted);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 12);
    lv_obj_t *input = lv_textarea_create(box);
    app->formula_input = input;
    lv_obj_set_size(input, width - 32, 102);
    lv_obj_set_pos(input, 16, source_only ? 172 : 40);
    lv_textarea_set_placeholder_text(input, "LaTeX，例如 E = mc^2");
    lv_textarea_set_max_length(input, AETHER_MARKDOWN_BYTES - 1U);
    lv_obj_set_style_text_font(input, app->store.fonts.code, 0);
    lv_obj_set_style_text_color(input, lv_color_hex(app->theme.ink), 0);
    lv_obj_set_style_text_color(input, lv_color_hex(app->theme.muted),
                                LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_opa(input, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(input, 0, 0);
    lv_obj_set_style_outline_width(input, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_pad_all(input, 0, 0);
    lv_obj_t *hint = shell_label(box, "Esc 取消 · Ctrl+Enter 完成",
                                 app->store.fonts.ui, app->theme.muted);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_LEFT, 16, -12);
    if (!toolbar_dialog_focus(app, &input, 1)) {
        close_toolbar_dialog(app);
        return false;
    }
    if (app->document) {
        AetherMarkdownDocument *note = app->tab->note;
        AetherMarkdownRevision *rev = &note->history[note->index];
        int32_t anchor = rev->anchor, cursor = rev->cursor;
        paper_render(app);
        rev->anchor = anchor;
        rev->cursor = cursor;
        position_editor(app, box, width);
    } else {
        lv_obj_t *block = formula_preview_view(box, &app->store.fonts,
                                               &app->theme, true);
        lv_obj_set_width(block, width - 32);
        lv_obj_set_pos(block, 16, 39);
        app->formula_preview = lv_obj_get_child(block, 0);
        if (lv_obj_get_user_data(app->formula_preview)) {
            lv_obj_set_style_max_height(app->formula_preview, 102, 0);
            lv_obj_set_scroll_dir(app->formula_preview, LV_DIR_ALL);
            verse_formula_display(app->formula_preview, "", 0);
        }
    }
    if (!watch_preview(app, input)) {
        close_toolbar_dialog(app);
        return false;
    }
    return true;
}

static bool contains_fence(const char *source, const char *end)
{
    for (const char *line = source; line < end;) {
        if (is_fence(line, end)) {
            return true;
        }
        const char *next = memchr(line, '\n', (size_t)(end - line));
        line = next ? next + 1 : end;
    }
    return false;
}

void formula_dialog_commit(VerseApp *app)
{
    const char *formula = lv_textarea_get_text(app->formula_input);
    if (!formula[0] || contains_fence(formula, formula + strlen(formula))) {
        if (app->status) {
            lv_label_set_text(app->status, "请输入有效公式");
        }
        return;
    }
    const char *text = aether_markdown_document_text(app->tab->note);
    size_t start = aether_markdown_document_offset(text, app->formula_first);
    size_t end = aether_markdown_document_offset(text, app->formula_last);
    const char *prefix = start && text[start - 1] != '\n' ? "\n" : "";
    const char *suffix = text[end] != '\n' ? "\n" : "";
    char value[AETHER_MARKDOWN_BYTES];
    int written = snprintf(value, sizeof(value), "%s$$\n%s\n$$%s",
                           prefix, formula, suffix);
    if (written >= 0 && (size_t)written < sizeof(value) &&
        verse_application_replace(&app->application, app->formula_first,
            app->formula_last, value, app->formula_first +
            aether_markdown_document_length(value))) {
        close_toolbar_dialog(app);
        app->refresh = true;
    } else if (app->status) {
        lv_label_set_text(app->status, "公式超过文档容量");
    }
}
