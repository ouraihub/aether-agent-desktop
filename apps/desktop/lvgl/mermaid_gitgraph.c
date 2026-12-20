#include "mermaid_gitgraph.h"
#include "mermaid_svg.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define GG_SOURCE 4096u
#define GG_BRANCHES 12u
#define GG_COMMITS 48u
#define GG_NAME 48u
#define GG_SVG_CAP 16384u
#define GG_X 72
#define GG_Y 72
#define GG_TOP 32
#define GG_LEFT 42

 typedef struct Branch { char name[GG_NAME]; int head; unsigned lane; } Branch;
 typedef struct Commit {
     char id[GG_NAME];
     int parent, merge_parent;
     unsigned branch;
     unsigned row;
 } Commit;
typedef struct Svg { char data[GG_SVG_CAP]; size_t used; } Svg;

static bool add(Svg *svg, const char *format, ...)
{
    va_list args; va_start(args, format);
    int n = vsnprintf(svg->data + svg->used, sizeof(svg->data) - svg->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof(svg->data) - svg->used) return false;
    svg->used += (size_t)n; return true;
}

static bool copy(char *out, const char *start, size_t len)
{
    while (len && (*start == ' ' || *start == '\t')) { ++start; --len; }
    while (len && (start[len - 1] == ' ' || start[len - 1] == '\t')) --len;
    if (!len || len >= GG_NAME) return false;
    if (*start == '"' && len >= 2 && start[len - 1] == '"') { ++start; len -= 2; }
    if (!len || len >= GG_NAME) return false;
    for (size_t i = 0; i < len; ++i) {
        if (start[i] == '"' || start[i] == '\\' ||
            (unsigned char)start[i] < 0x20u ||
            (unsigned char)start[i] == 0x7fu) return false;
    }
    memcpy(out, start, len); out[len] = '\0'; return true;
}

static int branch_find(const Branch *branches, unsigned count, const char *name)
{
    for (unsigned i = 0; i < count; ++i) if (!strcmp(branches[i].name, name)) return (int)i;
    return -1;
}

static int commit_find(const Commit *commits, unsigned count, const char *id)
{
    for (unsigned i = 0; i < count; ++i) if (!strcmp(commits[i].id, id)) return (int)i;
    return -1;
}

static bool read_name(const char *p, const char *end, char *out)
{
    return copy(out, p, (size_t)(end - p));
}

static bool commit_line(const char *p, const char *end, char *id, bool *has_id)
{
    *has_id = false;
    const char *key = NULL;
    for (const char *q = p; (size_t)(end - q) >= 4; ++q) {
        if (!memcmp(q, "id:", 3)) { key = q + 3; break; }
    }
    if (key) {
        while (key < end && *key == ' ') ++key;
        const char *limit = key;
        if (key < end && *key == '\"') {
            ++limit;
            while (limit < end && *limit != '\"') ++limit;
            if (limit == end) return false;
            ++limit;
        } else {
            while (limit < end && *limit != ' ') ++limit;
        }
        if (!read_name(key, limit, id)) return false;
        *has_id = true;
    }
    return true;
}

bool verse_mermaid_gitgraph(lv_obj_t *parent, const char *first,
                            const char *after, const VerseTheme *theme,
                            const VerseFonts *fonts)
{
    if (!parent || !first || !after || after < first || !theme || !fonts ||
        (size_t)(after - first) > GG_SOURCE) return false;
    Branch branches[GG_BRANCHES] = {{0}};
    Commit commits[GG_COMMITS] = {{0}};
    unsigned branch_count = 1, commit_count = 0;
    memcpy(branches[0].name, "main", 5);
    branches[0].head = -1;
    branches[0].lane = 0;
    unsigned current = 0;
    bool header = false;
    for (const char *line = first; line < after;) {
        const char *next = memchr(line, '\n', (size_t)(after - line));
        const char *end = next ? next : after;
        if (end > line && end[-1] == '\r') --end;
        while (line < end && (*line == ' ' || *line == '\t')) ++line;
        while (end > line && (end[-1] == ' ' || end[-1] == '\t')) --end;
        if (line < end) {
            if (!header) {
                size_t header_len = (size_t)(end - line);
                if (header_len < 8 || memcmp(line, "gitGraph", 8)) return false;
                if (header_len > 8 &&
                    !(header_len == 12 &&
                      (!memcmp(line + 8, " LR:", 4) ||
                       !memcmp(line + 8, " TB:", 4) ||
                       !memcmp(line + 8, " BT:", 4)))) return false;
                header = true;
            } else if ((size_t)(end - line) >= 7 && !memcmp(line, "branch ", 7)) {
                char name[GG_NAME];
                if (branch_count >= GG_BRANCHES || !read_name(line + 7, end, name) ||
                    branch_find(branches, branch_count, name) >= 0) return false;
                Branch *branch = &branches[branch_count];
                memcpy(branch->name, name, strlen(name) + 1);
                branch->head = branches[current].head;
                branch->lane = branch_count;
                current = branch_count++;
            } else if (((size_t)(end - line) >= 9 && !memcmp(line, "checkout ", 9)) ||
                       ((size_t)(end - line) >= 7 && !memcmp(line, "switch ", 7))) {
                size_t prefix = line[0] == 'c' ? 9u : 7u;
                char name[GG_NAME];
                if ((size_t)(end - line) < prefix ||
                    !read_name(line + prefix, end, name)) return false;
                int found = branch_find(branches, branch_count, name);
                if (found < 0) return false;
                current = (unsigned)found;
            } else {
                bool merge = (size_t)(end - line) > 6 && !memcmp(line, "merge ", 6);
                bool cherry = (size_t)(end - line) > 12 && !memcmp(line, "cherry-pick ", 12);
                bool commit = (size_t)(end - line) >= 6 && !memcmp(line, "commit", 6) &&
                              ((size_t)(end - line) == 6 || line[6] == ' ' || line[6] == '\t');
                if (!merge && !cherry && !commit) return false;
                if (commit_count >= GG_COMMITS) return false;
                Commit *item = &commits[commit_count];
                item->branch = current;
                item->parent = branches[current].head;
                item->merge_parent = -1;
                item->row = commit_count;
                bool has_id = false;
                if (commit) {
                    if (!commit_line(line, end, item->id, &has_id)) return false;
                } else if (merge) {
                    const char *from = line + 6, *attribute = end;
                    for (const char *q = from; q < end; ++q) {
                        size_t remain = (size_t)(end - q);
                        if ((remain >= 4 && !memcmp(q, " id:", 4)) ||
                            (remain >= 5 && !memcmp(q, " tag:", 5)) ||
                            (remain >= 6 && !memcmp(q, " type:", 6))) {
                            attribute = q;
                            break;
                        }
                    }
                    char name[GG_NAME];
                    if (!read_name(from, attribute, name)) return false;
                    int source = branch_find(branches, branch_count, name);
                    if (source < 0 || (unsigned)source == current ||
                        branches[source].head < 0) return false;
                    item->merge_parent = branches[source].head;
                    if (attribute < end) {
                        if (!commit_line(attribute, end, item->id, &has_id)) return false;
                    }
                } else {
                    const char *idkey = NULL;
                    for (const char *q = line + 12; (size_t)(end - q) >= 3; ++q) {
                        if (!memcmp(q, "id:", 3)) { idkey = q + 3; break; }
                    }
                    const char *id_end = idkey;
                    if (idkey) {
                        while (id_end < end && (*id_end == ' ' || *id_end == '\t')) ++id_end;
                        if (id_end < end && *id_end == '\"') {
                            ++id_end;
                            while (id_end < end && *id_end != '\"') ++id_end;
                            if (id_end == end) return false;
                            ++id_end;
                        } else {
                            while (id_end < end && *id_end != ' ') ++id_end;
                        }
                    }
                    if (!idkey || !read_name(idkey, id_end, item->id)) return false;
                    has_id = true;
                    int picked = commit_find(commits, commit_count, item->id);
                    if (picked < 0 || commits[picked].branch == current ||
                        item->parent < 0) return false;
                    item->merge_parent = commits[picked].parent;
                    if (commits[picked].merge_parent >= 0) {
                        item->parent = commits[picked].merge_parent;
                    }
                }
                if (!has_id) {
                    int length = snprintf(item->id, sizeof(item->id), "%u", commit_count + 1u);
                    if (length < 0 || (size_t)length >= sizeof(item->id)) return false;
                }
                if (commit_find(commits, commit_count, item->id) >= 0) return false;
                branches[current].head = (int)commit_count++;
            }
        }
        line = next ? next + 1 : after;
    }
    if (!header || !commit_count) return false;
    unsigned lanes = branch_count > 1 ? branch_count - 1 : 1;
    int width = GG_LEFT * 2 + (int)lanes * GG_X + 120;
    int height = GG_TOP * 2 + (int)commit_count * GG_Y;
    if (width > 1400 || height > 2600) return false;
    Svg svg = {{0}, 0};
    if (!add(&svg,
             "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" "
             "viewBox=\"0 0 %d %d\"><g fill=\"none\" stroke=\"#%06x\" stroke-width=\"3\">",
             width, height, width, height, theme->line & 0xffffffu)) return false;
    for (unsigned i = 0; i < commit_count; ++i) {
        const Commit *item = &commits[i];
        int lane = item->branch == 0 ? 0 : (int)item->branch - 1;
        int x = GG_LEFT + lane * GG_X, y = GG_TOP + (int)item->row * GG_Y;
        if (item->parent >= 0) {
            const Commit *prev = &commits[item->parent];
            int prev_lane = prev->branch == 0 ? 0 : (int)prev->branch - 1;
            int px = GG_LEFT + prev_lane * GG_X, py = GG_TOP + (int)prev->row * GG_Y;
            if (!add(&svg, "<path d=\"M%d %d L%d %d\"/>", px, py, x, y)) return false;
        }
        if (item->merge_parent >= 0) {
            const Commit *prev = &commits[item->merge_parent];
            int prev_lane = prev->branch == 0 ? 0 : (int)prev->branch - 1;
            int px = GG_LEFT + prev_lane * GG_X, py = GG_TOP + (int)prev->row * GG_Y;
            if (!add(&svg, "<path d=\"M%d %d L%d %d\" stroke-dasharray=\"5 4\"/>",
                     px, py, x, y)) return false;
        }
    }
    if (!add(&svg, "</g><g fill=\"#%06x\" stroke=\"#%06x\" stroke-width=\"2\">",
             theme->accent & 0xffffffu, theme->paper & 0xffffffu)) return false;
    for (unsigned i = 0; i < commit_count; ++i) {
        int lane = commits[i].branch == 0 ? 0 : (int)commits[i].branch - 1;
        int x = GG_LEFT + lane * GG_X, y = GG_TOP + (int)commits[i].row * GG_Y;
        if (!add(&svg, "<circle cx=\"%d\" cy=\"%d\" r=\"8\"/>", x, y)) return false;
    }
    if (!add(&svg, "</g></svg>")) return false;
    lv_obj_t *canvas = verse_mermaid_canvas(parent, width, height);
    if (!canvas) return false;
    if (!verse_mermaid_svg_render(canvas, svg.data, (uint32_t)width, (uint32_t)height)) {
        lv_obj_delete(canvas);
        return false;
    }
    for (unsigned i = 0; i < branch_count; ++i) {
        int lane = branches[i].lane == 0 ? 0 : (int)branches[i].lane - 1;
        int x = GG_LEFT + lane * GG_X;
        verse_mermaid_label(canvas, branches[i].name, x - 30, 2, 100, fonts->caption,
                            theme->muted, LV_TEXT_ALIGN_CENTER);
    }
    for (unsigned i = 0; i < commit_count; ++i) {
        int lane = commits[i].branch == 0 ? 0 : (int)commits[i].branch - 1;
        int x = GG_LEFT + lane * GG_X + 10;
        int y = GG_TOP + (int)commits[i].row * GG_Y - 10;
        verse_mermaid_label(canvas, commits[i].id, x, y, 100, fonts->caption,
                            theme->ink, LV_TEXT_ALIGN_LEFT);
    }
    return true;
}
