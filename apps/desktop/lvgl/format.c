#include "shell.h"

#include <commdlg.h>
#include <stdio.h>
#include <string.h>

bool format_image_file(VerseApp *app)
{
    wchar_t path[AETHER_MARKDOWN_PATH] = {0};
    OPENFILENAMEW dialog = {0};
    if (!app || !app->tab || !app->editor) {
        return false;
    }
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = app->window;
    dialog.lpstrFile = path;
    dialog.nMaxFile = AETHER_MARKDOWN_PATH;
    dialog.lpstrFilter = L"Images\0*.png;*.jpg;*.jpeg;*.gif;*.webp\0";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&dialog)) {
        return false;
    }
    char utf8[AETHER_MARKDOWN_PATH * 4];
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof(utf8), NULL, NULL)) {
        return false;
    }
    lv_obj_t *label = lv_textarea_get_label(app->editor);
    uint32_t a = lv_label_get_text_selection_start(label);
    uint32_t b = lv_label_get_text_selection_end(label);
    if (a == b || a == LV_LABEL_TEXT_SELECTION_OFF ||
        b == LV_LABEL_TEXT_SELECTION_OFF) {
        return false;
    }
    const char *text = aether_markdown_document_text(app->tab->note);
    size_t start = aether_markdown_document_offset(text, LV_MIN(a, b));
    size_t end = aether_markdown_document_offset(text, LV_MAX(a, b));
    char value[AETHER_MARKDOWN_BYTES];
    int written = snprintf(value, sizeof(value), "![%.*s](%s)",
                           (int)(end - start), text + start, utf8);
    if (written < 0 || (size_t)written >= sizeof(value)) {
        return false;
    }
    return verse_application_replace(&app->application, LV_MIN(a, b), LV_MAX(a, b),
                                     value, LV_MIN(a, b) +
                                     aether_markdown_document_length(value));
}

static bool format_action(Command command)
{
    return command >= BOLD && command <= CLEAR_STYLE;
}

static void markers(Command command, const char **left, const char **right)
{
    *left = *right = "";
    switch (command) {
        case BOLD: *left = *right = "**"; break;
        case ITALIC: *left = *right = "*"; break;
        case UNDERLINE: *left = "<u>"; *right = "</u>"; break;
        case INLINE_CODE: *left = *right = "`"; break;
        case STRIKE: *left = *right = "~~"; break;
        case HIGHLIGHT: *left = *right = "=="; break;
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
    if (command == CLEAR_STYLE) {
        static const Command styles[] = {BOLD, ITALIC, UNDERLINE, INLINE_CODE,
            STRIKE, HIGHLIGHT, FORMULA_INLINE, SUBSCRIPT, SUPERSCRIPT, COMMENT};
        size_t size = end - start;
        memcpy(value, text + start, size);
        value[size] = 0;
        for (size_t i = 0; i < sizeof(styles) / sizeof(styles[0]); ++i) {
            markers(styles[i], &left, &right);
            size_t a = strlen(left), b = strlen(right);
            if (size >= a + b && !memcmp(value, left, a) &&
                !memcmp(value + size - b, right, b)) {
                memmove(value, value + a, size - a - b);
                size -= a + b;
                value[size] = 0;
            }
        }
        return replace_selection(app, first, last, value);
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

bool apply_format(VerseApp *app, int32_t first, int32_t last, Command command)
{
    return app && app->tab && format_action(command) &&
           apply(app, first, last, command);
}

bool format_command(VerseApp *app, Command command)
{
    if (!app || !app->tab || !format_action(command)) {
        return false;
    }
    if (app->editor) {
        lv_obj_t *label = lv_textarea_get_label(app->editor);
        uint32_t a = lv_label_get_text_selection_start(label);
        uint32_t b = lv_label_get_text_selection_end(label);
        if (a != b && a != LV_LABEL_TEXT_SELECTION_OFF &&
            b != LV_LABEL_TEXT_SELECTION_OFF) {
            return apply_format(app, (int32_t)LV_MIN(a, b),
                                (int32_t)LV_MAX(a, b), command);
        }
    } else {
        AetherMarkdownRevision *revision =
            &app->tab->note->history[app->tab->note->index];
        int32_t first = LV_MIN(revision->anchor, revision->cursor);
        int32_t last = LV_MAX(revision->anchor, revision->cursor);
        if (first != last) {
            return apply_format(app, first, last, command);
        }
    }
    if (app->status) {
        lv_label_set_text(app->status, "请先选择要格式化的文本");
    }
    return false;
}
