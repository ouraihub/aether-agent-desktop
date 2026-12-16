#include "shell.h"

#include <lvgl/font/lv_tiny_ttf.h>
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

void load_fonts(FontStore *store)
{
    store->data[0] = map_face(L"msyh.ttc");
    if (!store->data[0].base) {
        store->data[0] = map_face(L"simsun.ttc");
    }
    store->data[1] = map_face(L"msyhbd.ttc");
    store->data[2] = map_face(L"consola.ttf");
    store->data[3] = map_face(L"georgia.ttf");
    VerseFonts *fonts = &store->fonts;
    fonts->body = face(store, 0, 16, &lv_font_source_han_sans_sc_16_cjk);
    fonts->caption = face(store, 0, 12, fonts->body);
    fonts->ui = face(store, 0, 14, fonts->body);
    fonts->bold = face(store, 1, 16, fonts->body);
    fonts->h1 = face(store, 1, 32, fonts->bold);
    fonts->h2 = face(store, 1, 24, fonts->bold);
    fonts->code = face(store, 2, 14, fonts->ui);
    store->brand = face(store, 3, 46, fonts->h1);
}

void release_fonts(FontStore *store)
{
    while (store->count) {
        lv_tiny_ttf_destroy(store->owned[--store->count]);
    }
    for (int i = 0; i < 4; ++i) {
        if (store->data[i].base) {
            UnmapViewOfFile(store->data[i].base);
        }
    }
}
