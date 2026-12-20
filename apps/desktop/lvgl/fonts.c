#include "shell.h"
#include "aether/markdown/math.h"

#include <lvgl/font/lv_tiny_ttf.h>
#include <string.h>
#include <wchar.h>

/* A file mapping keeps the TTC alive across all sizes without copying it. */
static FontData map_face(const wchar_t *name)
{
    wchar_t path[MAX_PATH];
    UINT n = GetWindowsDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH || wcscat_s(path, MAX_PATH, L"\\Fonts\\") ||
        wcscat_s(path, MAX_PATH, name)) {
        return (FontData){0};
    }
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return (FontData){0};
    }
    FontData data = {0};
    LARGE_INTEGER size;
    if (GetFileSizeEx(file, &size) && size.QuadPart > 12) {
        HANDLE mapping = CreateFileMappingW(file, NULL, PAGE_READONLY, 0, 0, NULL);
        if (mapping) {
            data.base = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
            data.size = (size_t)size.QuadPart;
            CloseHandle(mapping);
        }
    }
    CloseHandle(file);
    return data;
}

static const lv_font_t *face(FontStore *store, int source, int size,
                             const lv_font_t *fallback)
{
    FontData data = store->data[source];
    lv_font_t *font = data.base ?
        lv_tiny_ttf_create_data(data.base, data.size, size) : NULL;
    if (!font) {
        return fallback;
    }
    font->fallback = fallback;
    store->owned[store->count++] = font;
    return font;
}

static uint16_t oblique_shift(uint16_t height)
{
    return height ? (uint16_t)((height - 1u) / 5u) : 0;
}

static bool oblique_glyph(const lv_font_t *font, lv_font_glyph_dsc_t *glyph,
                          uint32_t letter, uint32_t next)
{
    const lv_font_t *upright = font->dsc;
    if (!upright->get_glyph_dsc(upright, glyph, letter, next)) {
        return false;
    }
    if (glyph->box_w) {
        uint16_t shift = oblique_shift(glyph->box_h);
        glyph->box_w = (uint16_t)(glyph->box_w + shift);
        glyph->adv_w = (uint16_t)(glyph->adv_w + shift);
    }
    return true;
}

static const void *oblique_bitmap(lv_font_glyph_dsc_t *glyph, lv_draw_buf_t *buf)
{
    lv_font_glyph_dsc_t original = *glyph;
    original.resolved_font = glyph->resolved_font->dsc;
    original.box_w = (uint16_t)(glyph->box_w - oblique_shift(glyph->box_h));
    uint32_t stride = lv_draw_buf_width_to_stride(original.box_w, LV_COLOR_FORMAT_A8);
    /* The built-in font decodes into scratch; TinyTTF lends a cached bitmap.
     * Keep the wider output descriptor and never modify the cached data. */
    lv_draw_buf_t scratch = *buf;
    scratch.header.w = original.box_w;
    scratch.header.stride = stride;
    const lv_draw_buf_t *source = lv_font_get_glyph_bitmap(&original, &scratch);
    if (!source) {
        lv_font_glyph_release_draw_data(&original);
        return NULL;
    }
    /* Bottom to top also works in place when the wider mask has a new stride. */
    for (uint32_t row = glyph->box_h; row-- > 0;) {
        uint32_t shift = (glyph->box_h - 1u - row) / 5u;
        uint8_t *out = buf->data + row * buf->header.stride;
        const uint8_t *in = source->data + row * source->header.stride;
        if (source == &scratch) {
            memmove(out + shift, in, original.box_w);
        } else {
            memcpy(out + shift, in, original.box_w);
        }
        memset(out, 0, shift);
        memset(out + shift + original.box_w, 0,
               buf->header.stride - shift - original.box_w);
    }
    lv_font_glyph_release_draw_data(&original);
    lv_draw_buf_flush_cache(buf, NULL);
    return buf;
}

static const lv_font_t *oblique(lv_font_t *font, const lv_font_t *upright,
                                const lv_font_t *fallback)
{
    *font = *upright;
    font->dsc = upright;
    font->fallback = fallback;
    font->get_glyph_dsc = oblique_glyph;
    font->get_glyph_bitmap = oblique_bitmap;
    font->release_glyph = NULL;
    font->static_bitmap = 0;
    return font;
}

void load_fonts(FontStore *store)
{
    store->data[0] = map_face(L"msyh.ttc");
    if (!store->data[0].base) {
        store->data[0] = map_face(L"simsun.ttc");
    }
    store->data[1] = map_face(L"msyhbd.ttc");
    store->data[2] = map_face(L"consola.ttf");
    store->data[3] = map_face(L"georgia.ttf");
    store->data[4] = map_face(L"segoeuii.ttf");
    store->data[5] = map_face(L"segoeuiz.ttf");
    store->data[6] = map_face(L"cambria.ttc");
    store->data[7] = map_face(L"timesi.ttf");
    store->data[8] = map_face(L"timesbd.ttf");
    VerseFonts *fonts = &store->fonts;
    fonts->body = face(store, 0, 16, &lv_font_source_han_sans_sc_16_cjk);
    fonts->caption = face(store, 0, 12, fonts->body);
    fonts->ui = face(store, 0, 14, fonts->body);
    fonts->bold = face(store, 1, 16, fonts->body);
    fonts->h1 = face(store, 1, 32, fonts->bold);
    fonts->h2 = face(store, 1, 24, fonts->bold);
    const lv_font_t *builtin = oblique(&store->oblique[0],
                                      &lv_font_source_han_sans_sc_16_cjk, NULL);
    const lv_font_t *body = fonts->body == &lv_font_source_han_sans_sc_16_cjk ?
        builtin : oblique(&store->oblique[1], fonts->body, builtin);
    const lv_font_t *bold = fonts->bold == fonts->body ?
        body : oblique(&store->oblique[2], fonts->bold, body);
    const lv_font_t *h1 = fonts->h1 == fonts->bold ?
        bold : oblique(&store->oblique[3], fonts->h1, bold);
    const lv_font_t *h2 = fonts->h2 == fonts->bold ?
        bold : oblique(&store->oblique[4], fonts->h2, bold);
    fonts->italic = face(store, 4, 16, body);
    fonts->bold_italic = face(store, 5, 16, bold);
    fonts->h1_italic = face(store, 5, 32, h1);
    fonts->h2_italic = face(store, 5, 24, h2);
    fonts->code = face(store, 2, 14, fonts->ui);
    store->brand = face(store, 3, 46, fonts->h1);
    static const int sizes[] = {23, 16, 11};
    for (int level = 0; level < 3; ++level) {
        int size = sizes[level];
        const lv_font_t *upright = face(store, 6, size, fonts->body);
        fonts->math[AETHER_MATH_UPRIGHT][level] = upright;
        fonts->math[AETHER_MATH_ITALIC][level] = face(store, 7, size, upright);
        fonts->math[AETHER_MATH_BOLD][level] = face(store, 8, size, upright);
    }
}

void release_fonts(FontStore *store)
{
    while (store->count) {
        lv_tiny_ttf_destroy(store->owned[--store->count]);
    }
    for (size_t i = 0; i < sizeof(store->data) / sizeof(store->data[0]); ++i) {
        if (store->data[i].base) {
            UnmapViewOfFile(store->data[i].base);
        }
    }
}
