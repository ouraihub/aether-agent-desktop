#include "shell.h"
#include "paper.h"

#include <lvgl/drivers/windows/lv_windows_display.h>
#include <lvgl/drivers/windows/lv_windows_input.h>

int verse_run(VerseApp *app);

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show)
{
    (void)instance;
    (void)previous;
    (void)show;
    (void)args;
    static VerseApp app;
    static PaperMap map;
    app.map = &map;
    verse_application_init(&app.application);
    app.transition = true;
    app.sidebar = true;
    app.toolbar = true;
    app.statusbar = true;
    app.read_only = false;
    app.refresh = true;
    verse_load_preferences(&app.ui, &app.code);
    verse_palette(&app.theme, app.ui, app.code);
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    lv_init();
    load_fonts(&app.store);
    lv_display_t *display = lv_windows_create_display(
        L"Verse", 1240, 820, 100, false, false);
    int result = 1;
    if (!display) {
        goto cleanup;
    }
    lv_lock();
    app.window = lv_windows_get_display_window_handle(display);
    app.screen = lv_screen_active();
    bool ready = lv_windows_acquire_pointer_indev(display) &&
                 lv_windows_acquire_keypad_indev(display);
    lv_unlock();
    if (!ready || !bind_window(&app)) {
        PostMessageW(app.window, WM_CLOSE, 0, 0);
        goto cleanup;
    }
    verse_run(&app);
    result = 0;
cleanup:
    for (int i = 0; i < app.count; ++i) {
        if (app.tabs[i].lease) {
            CloseHandle(app.tabs[i].lease);
        }
    }
    aether_md_inline_free(app.inline_model);
    verse_application_clear(&app.application);
    release_fonts(&app.store);
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    return result;
}
