#include "shell.h"
#include "icons.h"

#include <stdio.h>
#include <string.h>

AetherMdStyle inline_style(Command action)
{
    switch (action) {
    case BOLD: return AETHER_MD_BOLD;
    case ITALIC: return AETHER_MD_ITALIC;
    case UNDERLINE: return AETHER_MD_UNDERLINE;
    case STRIKE: return AETHER_MD_STRIKE;
    case INLINE_CODE: return AETHER_MD_CODE;
    case HIGHLIGHT: return AETHER_MD_HIGHLIGHT;
    default: return AETHER_MD_CLEAR;
    }
}

const AetherMdInline *format_model(VerseApp *app)
{
    const AetherMarkdownDocument *note = app->tab ? app->tab->note : NULL;
    const char *source = note ? aether_markdown_document_text(note) : NULL;
    uint64_t change = note ? note->change : 0;
    if (app->inline_note != note || app->inline_source != source ||
        app->inline_change != change) {
        aether_md_inline_free(app->inline_model);
        app->inline_model = source ? aether_md_inline_parse(source) : NULL;
        app->inline_note = note;
        app->inline_source = source;
        app->inline_change = change;
        app->inline_state_valid = false;
    }
    return app->inline_model;
}

static bool format_range(const VerseApp *app, int32_t *first, int32_t *last)
{
    if (!app->tab || app->read_only) {
        return false;
    }
    if (app->editor) {
        lv_obj_t *label = lv_textarea_get_label(app->editor);
        uint32_t a = lv_label_get_text_selection_start(label);
        uint32_t b = lv_label_get_text_selection_end(label);
        if (a == b || LV_MAX(a, b) >= AETHER_MARKDOWN_BYTES) {
            return false;
        }
        *first = (int32_t)LV_MIN(a, b);
        *last = (int32_t)LV_MAX(a, b);
    } else {
        const AetherMarkdownDocument *note = app->tab->note;
        const AetherMarkdownRevision *rev = &note->history[note->index];
        *first = LV_MIN(rev->cursor, rev->anchor);
        *last = LV_MAX(rev->cursor, rev->anchor);
    }
    return *first >= 0 && *first < *last;
}

AetherMdFormatState format_state(VerseApp *app)
{
    int32_t first, last;
    if (!format_range(app, &first, &last)) {
        return (AetherMdFormatState){0};
    }
    const AetherMdInline *model = format_model(app);
    if (!app->inline_state_valid || first != app->inline_first || last != app->inline_last) {
        const char *source = app->inline_source;
        app->inline_state = aether_md_format_state(model,
            aether_markdown_document_offset(source, first),
            aether_markdown_document_offset(source, last));
        app->inline_first = first;
        app->inline_last = last;
        app->inline_state_valid = true;
    }
    return app->inline_state;
}

void format_button_state(VerseApp *app, lv_obj_t *button, bool enabled, bool active)
{
    bool disabled = !enabled;
    if (lv_obj_has_state(button, LV_STATE_DISABLED) == disabled &&
        lv_obj_has_state(button, LV_STATE_CHECKED) == active) {
        return;
    }
    lv_obj_set_disabled(button, disabled);
    lv_obj_set_checked(button, active);
    lv_obj_set_style_bg_color(button, lv_color_hex(app->theme.accent_soft),
                              LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_CHECKED);
    lv_obj_t *icon = lv_obj_get_child(button, 0);
    if (icon) {
        verse_icon_color(icon, disabled ? app->theme.muted :
                         active ? app->theme.accent : app->theme.soft);
    }
}

static int32_t scalar_count(const char *text, size_t size)
{
    int32_t count = 0;
    for (size_t i = 0; i < size; ++i) {
        count += ((unsigned char)text[i] & 192u) != 128u;
    }
    return count;
}

static bool apply_inline(VerseApp *app, int32_t first, int32_t last,
                         AetherMdStyle style)
{
    const AetherMdInline *model = format_model(app);
    const char *source = app->inline_source;
    char value[AETHER_MARKDOWN_BYTES];
    AetherMdEdit edit;
    if (!aether_md_inline_edit(model, aether_markdown_document_offset(source, first),
                               aether_markdown_document_offset(source, last),
                               style, value, sizeof(value), &edit)) {
        return false;
    }
    int32_t from = scalar_count(source, edit.first);
    int32_t to = from + scalar_count(source + edit.first, edit.last - edit.first);
    int32_t a = from + scalar_count(value, edit.selection_first);
    int32_t b = from + scalar_count(value, edit.selection_last);
    if (!verse_application_replace(&app->application, from, to, value, b)) {
        return false;
    }
    AetherMarkdownDocument *note = app->tab->note;
    note->history[note->index - 1].anchor = first;
    note->history[note->index - 1].cursor = last;
    note->history[note->index].anchor = a;
    app->tab->selected_from = (uint32_t)a;
    app->tab->selected_to = (uint32_t)b;
    app->refresh = true;
    return true;
}

static bool format_action(Command command)
{
    return command >= BOLD && command <= CLEAR_STYLE;
}

static void markers(Command command, const char **left, const char **right)
{
    *left = *right = "";
    switch (command) {
        case FORMULA_INLINE: *left = *right = "$"; break;
        case SUBSCRIPT: *left = "<sub>"; *right = "</sub>"; break;
        case SUPERSCRIPT: *left = "<sup>"; *right = "</sup>"; break;
        case COMMENT: *left = "<!-- "; *right = " -->"; break;
        default: break;
    }
}

static bool replace_selection(VerseApp *app, int32_t first, int32_t last,
                              const char *value)
{
    if (!verse_application_replace(&app->application, first, last, value,
                                   first + aether_markdown_document_length(value))) {
        return false;
    }
    app->refresh = true;
    return true;
}

static bool apply(VerseApp *app, int32_t first, int32_t last, Command command)
{
    const char *text = aether_markdown_document_text(app->tab->note);
    size_t start = aether_markdown_document_offset(text, first);
    size_t end = aether_markdown_document_offset(text, last);
    char value[AETHER_MARKDOWN_BYTES];
    const char *left;
    const char *right;
    if (end <= start || end - start >= sizeof(value)) {
        return false;
    }
    if (command == LINK_REMOVE) {
        const char *open = memchr(text + start, '[', end - start);
        const char *close = memchr(text + start, ']', end - start);
        if (!open || !close || close <= open || close[1] != '(') {
            return false;
        }
        const char *url = memchr(close + 2, ')', (text + end) - close - 2);
        if (!url) {
            return false;
        }
        size_t size = (size_t)(close - open - 1);
        memcpy(value, open + 1, size);
        value[size] = 0;
        return replace_selection(app, first, last, value);
    }
    if (command == IMAGE) {
        int n = snprintf(value, sizeof(value), "![%.*s](image.png)",
                         (int)(end - start), text + start);
        return n >= 0 && (size_t)n < sizeof(value) &&
               replace_selection(app, first, last, value);
    }
    if (command == IMAGE_SIZE) {
        int n = snprintf(value, sizeof(value), "%.*s{width=50%%}",
                         (int)(end - start), text + start);
        return n >= 0 && (size_t)n < sizeof(value) &&
               replace_selection(app, first, last, value);
    }
    markers(command, &left, &right);
    size_t a = strlen(left), b = strlen(right);
    bool wrapped = end - start >= a + b && !memcmp(text + start, left, a) &&
                   !memcmp(text + end - b, right, b);
    int n = wrapped
        ? snprintf(value, sizeof(value), "%.*s", (int)(end - start - a - b),
                   text + start + a)
        : snprintf(value, sizeof(value), "%s%.*s%s", left,
                   (int)(end - start), text + start, right);
    return n >= 0 && (size_t)n < sizeof(value) &&
           replace_selection(app, first, last, value);
}

bool format_command(VerseApp *app, Command command)
{
    int32_t first, last;
    if (!format_action(command)) {
        return false;
    }
    if (format_range(app, &first, &last)) {
        AetherMdStyle style = inline_style(command);
        if (style == AETHER_MD_CLEAR && command != CLEAR_STYLE) {
            return apply(app, first, last, command);
        }
        if (apply_inline(app, first, last, style)) {
            return true;
        }
        if (app->status) {
            lv_label_set_text(app->status, "当前选区无法安全应用此格式");
        }
        return false;
    }
    if (app->status) {
        lv_label_set_text(app->status, "请先选择要格式化的文本");
    }
    return false;
}
