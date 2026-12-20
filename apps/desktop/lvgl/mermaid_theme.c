#include "mermaid_theme.h"

#include <string.h>
#include <yyjson.h>

typedef struct ThemeColors {
    const char *name;
    uint32_t paper, raised, ink, line, accent;
} ThemeColors;

static bool is(const char *p, const char *end, const char *word)
{
    size_t n = strlen(word);
    return (size_t)(end - p) == n && memcmp(p, word, n) == 0;
}

static bool space(char ch)
{
    return ch == ' ' || ch == '\t' || ch == '\r';
}

static void trim(const char **p, const char **end)
{
    while (*p < *end && space(**p)) ++*p;
    while (*end > *p && space((*end)[-1])) --*end;
}

static bool unquote(const char **p, const char **end)
{
    if (*p < *end && (**p == '"' || **p == '\'')) {
        if (*end - *p < 2 || (*end)[-1] != **p) return false;
        ++*p;
        --*end;
    }
    return true;
}

bool verse_mermaid_color(const char *p, const char *end, uint32_t *color)
{
    trim(&p, &end);
    if (end - p == 7 || end - p == 4) {
        if (*p == '#') {
            unsigned shift = end - p == 4 ? 8U : 4U;
            uint32_t result = 0;
            while (++p < end) {
                unsigned value;
                if (*p >= '0' && *p <= '9') value = (unsigned)(*p - '0');
                else if (*p >= 'a' && *p <= 'f') value = (unsigned)(*p - 'a') + 10;
                else if (*p >= 'A' && *p <= 'F') value = (unsigned)(*p - 'A') + 10;
                else return false;
                result = (result << shift) | (shift == 8 ? value * 17 : value);
            }
            *color = result;
            return true;
        }
    }
    static const struct { const char *name; uint32_t rgb; } colors[] = {
        {"black", 0x000000}, {"white", 0xffffff}, {"red", 0xff0000},
        {"blue", 0x0000ff}, {"green", 0x008000}, {"gray", 0x808080},
        {"orange", 0xffa500}, {"yellow", 0xffff00}, {"purple", 0x800080},
    };
    for (size_t i = 0; i < sizeof(colors) / sizeof(*colors); ++i) {
        if (is(p, end, colors[i].name)) {
            *color = colors[i].rgb;
            return true;
        }
    }
    return false;
}

static bool palette(VerseTheme *theme, const char *p, const char *end)
{
    static const ThemeColors colors[] = {
        {"default", 0xffffff, 0xececff, 0x262532, 0x53536b, 0x7862b2},
        {"base", 0xffffff, 0xfff4d9, 0x302719, 0x6c5d41, 0x946525},
        {"neutral", 0xffffff, 0xeeeeee, 0x292929, 0x525252, 0x666666},
        {"dark", 0x202029, 0x333341, 0xf3f3fb, 0xc3c3d2, 0xb8a8ef},
        {"forest", 0xf3fbf0, 0xd4edc9, 0x20341d, 0x3e6536, 0x366920},
    };
    for (size_t i = 0; i < sizeof(colors) / sizeof(*colors); ++i) {
        const ThemeColors *entry = &colors[i];
        if (is(p, end, entry->name)) {
            theme->paper = theme->soft = theme->chrome = entry->paper;
            theme->raised = theme->accent_soft = entry->raised;
            theme->ink = theme->code_ink = entry->ink;
            theme->line = theme->muted = entry->line;
            theme->accent = theme->accent_ink = entry->accent;
            return true;
        }
    }
    return false;
}

static bool variable(VerseTheme *theme, const char *key, const char *key_end,
                     const char *p, const char *end)
{
    uint32_t color;
    if (!verse_mermaid_color(p, end, &color)) return false;
    if (is(key, key_end, "background")) {
        theme->paper = theme->soft = theme->chrome = color;
    } else if (is(key, key_end, "primaryColor")) {
        theme->raised = theme->accent_soft = color;
    } else if (is(key, key_end, "primaryTextColor") ||
               is(key, key_end, "textColor")) {
        theme->ink = theme->code_ink = color;
    } else if (is(key, key_end, "primaryBorderColor")) {
        theme->accent = theme->accent_ink = color;
    } else if (is(key, key_end, "lineColor")) {
        theme->line = theme->muted = color;
    } else {
        return false;
    }
    return true;
}

static const char *line_end(const char *p, const char *end)
{
    const char *newline = memchr(p, '\n', (size_t)(end - p));
    return newline ? newline : end;
}

static bool yaml(const char **first, const char *after, VerseTheme *theme)
{
    const char *p = *first;
    const char *variables = NULL;
    const char *variables_end = NULL;
    bool config = false;
    bool themed = false;
    while (p < after) {
        const char *raw = p;
        const char *line = p;
        const char *end = line_end(p, after);
        p = end < after ? end + 1 : after;
        trim(&line, &end);
        if (is(line, end, "---")) {
            if (!config || (!themed && !variables)) return false;
            *first = p;
            for (const char *row = variables; row && row < variables_end;) {
                const char *last = line_end(row, variables_end);
                const char *key = row;
                row = last < variables_end ? last + 1 : variables_end;
                trim(&key, &last);
                if (key == last || *key == '#') continue;
                const char *colon = memchr(key, ':', (size_t)(last - key));
                if (!colon) return false;
                const char *key_end = colon;
                trim(&key, &key_end);
                const char *value = colon + 1;
                trim(&value, &last);
                if (!unquote(&value, &last) ||
                    !variable(theme, key, key_end, value, last)) return false;
            }
            return true;
        }
        if (line == end || *line == '#') {
            if (variables_end == raw) variables_end = p;
            continue;
        }
        size_t indent = (size_t)(line - raw);
        if (is(line, end, "config:") && indent == 0 && !config) {
            config = true;
        } else if (config && indent == 2 && is(line, end, "themeVariables:") &&
                   !variables) {
            variables = variables_end = p;
        } else if (config && indent == 2 && end - line >= 6 &&
                   memcmp(line, "theme:", 6) == 0 && !themed) {
            const char *value = line + 6;
            trim(&value, &end);
            if (!unquote(&value, &end) || !palette(theme, value, end)) return false;
            themed = true;
        } else if (variables_end == raw && indent == 4 &&
                   memchr(line, ':', (size_t)(end - line))) {
            variables_end = p;
        } else {
            return false;
        }
    }
    return false;
}

static bool configuration(VerseTheme *theme, yyjson_val *root)
{
    if (!yyjson_is_obj(root) || yyjson_obj_size(root) == 0) return false;
    yyjson_val *preset = yyjson_obj_get(root, "theme");
    yyjson_val *variables = yyjson_obj_get(root, "themeVariables");
    if (yyjson_obj_size(root) != (size_t)(preset != NULL) +
                                (size_t)(variables != NULL)) return false;
    if (preset) {
        const char *name = yyjson_get_str(preset);
        if (!name || !palette(theme, name, name + yyjson_get_len(preset)))
            return false;
    }
    if (variables) {
        if (!yyjson_is_obj(variables)) return false;
        size_t idx, max;
        yyjson_val *key, *value;
        yyjson_obj_foreach(variables, idx, max, key, value) {
            const char *name = yyjson_get_str(key);
            const char *color = yyjson_get_str(value);
            if (!color || !variable(theme, name, name + yyjson_get_len(key),
                                     color, color + yyjson_get_len(value)))
                return false;
        }
    }
    return true;
}

bool verse_mermaid_theme(const char **first, const char *after,
                         VerseTheme *theme, bool *configured)
{
    const char *p = *first;
    const char *end = line_end(p, after);
    trim(&p, &end);
    *configured = false;
    if (is(p, end, "---")) {
        const char *newline = line_end(*first, after);
        *first = newline < after ? newline + 1 : after;
        *configured = true;
        return yaml(first, after, theme);
    }
    static const char init[] = "%%{init:";
    size_t prefix = sizeof(init) - 1;
    if ((size_t)(end - p) < prefix || memcmp(p, init, prefix) != 0) return true;
    const char *json = p + prefix;
    const char *close = json;
    while (after - close >= 3 && memcmp(close, "}%%", 3) != 0) ++close;
    if (after - close < 3 || close - json > 2048) return false;
    const char *tail = close + 3;
    const char *last = line_end(tail, after);
    end = last;
    trim(&tail, &end);
    if (tail != end) return false;
    yyjson_doc *document = yyjson_read(json, (size_t)(close - json), 0);
    if (!document) return false;
    bool ok = configuration(theme, yyjson_doc_get_root(document));
    yyjson_doc_free(document);
    *first = last < after ? last + 1 : after;
    *configured = true;
    return ok;
}
