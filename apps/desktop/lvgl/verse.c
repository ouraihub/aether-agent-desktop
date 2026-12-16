#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include <lvgl/lvgl.h>
#include <lvgl/drivers/windows/lv_windows_display.h>
#include <lvgl/drivers/windows/lv_windows_input.h>

#include "markdown.h"

#ifndef AETHER_VERSE_SAMPLE_PATH
#error AETHER_VERSE_SAMPLE_PATH must name the isolated sample copy
#endif

#define WINDOW_WIDTH 1240
#define WINDOW_HEIGHT 820
#define TOP_HEIGHT 46
#define SIDEBAR_WIDTH 264
#define STATUS_HEIGHT 28
#define SAMPLE_CAPACITY 16384

typedef struct VerseApp {
    lv_display_t *display;
    lv_obj_t *screen;
    lv_obj_t *paper;
    lv_obj_t *document;
    lv_obj_t *status;
    bool dark;
    VerseTheme theme;
    char source[SAMPLE_CAPACITY];
} VerseApp;

extern const lv_font_t verse_cjk_16;
static const lv_font_t *const ui_font = &verse_cjk_16;

static void set_theme(VerseApp *app)
{
    if (app->dark) {
        app->theme = (VerseTheme){
            0x202327, 0x1d2025, 0x292d33, 0xe4e6e8,
            0x9299a2, 0x383d44, 0x61b6a0, 0x61b6a0, 0x282a36};
    } else {
        app->theme = (VerseTheme){
            0xf0f1ef, 0xfcfcfb, 0xffffff, 0x30343b,
            0x858b91, 0xe7e8e5, 0x1e7f6b, 0x1e7f6b, 0xf2f2f0};
    }
}

static void style_panel(lv_obj_t *obj, uint32_t color, uint32_t border)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(border), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_radius(obj, 10, 0);
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *value,
                            uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, value);
    lv_obj_set_style_text_font(label, ui_font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_line_space(label, 8, 0);
    return label;
}

static lv_obj_t *make_button(lv_obj_t *parent, const char *caption,
                             VerseApp *app, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_style_bg_color(button, lv_color_hex(app->theme.raised), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(app->theme.line), 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_radius(button, 7, 0);
    lv_obj_set_style_pad_hor(button, 10, 0);
    lv_obj_set_style_pad_ver(button, 6, 0);
    lv_obj_t *label = make_label(button, caption, app->theme.ink);
    lv_obj_center(label);
    if (callback != NULL) {
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, app);
    }
    return button;
}


static bool load_sample(VerseApp *app)
{
    FILE *file = _wfopen(AETHER_VERSE_SAMPLE_PATH, L"rb");
    if (file == NULL) {
        return false;
    }
    size_t count = fread(app->source, 1, sizeof(app->source) - 1, file);
    bool ok = !ferror(file) && fclose(file) == 0;
    if (!ok || count == sizeof(app->source) - 1) {
        return false;
    }
    app->source[count] = '\0';
    return true;
}

static void render_markdown(VerseApp *app)
{
    verse_markdown_render(app->document, app->source, &app->theme,
                          ui_font);
}

static void rebuild(VerseApp *app);

static void toggle_theme(lv_event_t *event)
{
    VerseApp *app = lv_event_get_user_data(event);
    app->dark = !app->dark;
    rebuild(app);
}

static void rebuild(VerseApp *app)
{
    set_theme(app);
    lv_obj_clean(app->screen);
    lv_obj_set_style_bg_color(app->screen, lv_color_hex(app->theme.chrome), 0);
    lv_obj_set_style_bg_opa(app->screen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(app->screen, 0, 0);
    lv_obj_set_style_border_width(app->screen, 0, 0);
    lv_obj_set_flex_flow(app->screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(app->screen, 0, 0);

    lv_obj_t *top = lv_obj_create(app->screen);
    lv_obj_set_size(top, LV_PCT(100), TOP_HEIGHT);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(top, 16, 0);
    lv_obj_set_style_pad_column(top, 18, 0);
    style_panel(top, app->theme.chrome, app->theme.line);
    make_button(top, "M", app, NULL);
    make_button(top, "D", app, NULL);
    make_button(top, "S", app, NULL);
    make_button(top, "+", app, NULL);
    lv_obj_t *spacer = lv_obj_create(top);
    lv_obj_set_size(spacer, 1, 1);
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_set_style_bg_opa(spacer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer, 0, 0);
    make_button(top, app->dark ? "浅色" : "深色", app, toggle_theme);
    make_button(top, "···", app, NULL);

    lv_obj_t *body = lv_obj_create(app->screen);
    lv_obj_set_width(body, LV_PCT(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(body, 0, 0);
    lv_obj_set_style_pad_column(body, 0, 0);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(body, 0, 0);

    lv_obj_t *sidebar = lv_obj_create(body);
    lv_obj_set_size(sidebar, SIDEBAR_WIDTH, LV_PCT(100));
    lv_obj_set_flex_flow(sidebar, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(sidebar, 16, 0);
    lv_obj_set_style_pad_row(sidebar, 10, 0);
    style_panel(sidebar, app->theme.chrome, app->theme.line);
    make_label(sidebar, "工作区", app->theme.muted);
    make_button(sidebar, "打开文件夹", app, NULL);
    make_label(sidebar, "最近记录", app->theme.muted);
    make_button(sidebar, "雨后手记", app, NULL);

    lv_obj_t *area = lv_obj_create(body);
    lv_obj_set_flex_grow(area, 1);
    lv_obj_set_height(area, LV_PCT(100));
    lv_obj_set_style_pad_all(area, 8, 0);
    lv_obj_set_flex_flow(area, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(area, 8, 0);
    lv_obj_set_style_bg_opa(area, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(area, 0, 0);

    lv_obj_t *tabs = lv_obj_create(area);
    lv_obj_set_size(tabs, LV_PCT(100), 42);
    lv_obj_set_flex_flow(tabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tabs, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(tabs, 12, 0);
    style_panel(tabs, app->theme.raised, app->theme.line);
    make_label(tabs, "雨后手记   x", app->theme.ink);

    app->paper = lv_obj_create(area);
    lv_obj_set_size(app->paper, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(app->paper, 1);
    lv_obj_set_style_pad_all(app->paper, 0, 0);
    lv_obj_set_style_margin_top(app->paper, 8, 0);
    lv_obj_set_scrollbar_mode(app->paper, LV_SCROLLBAR_MODE_AUTO);
    style_panel(app->paper, app->theme.paper, app->theme.line);

    app->document = lv_obj_create(app->paper);
    lv_obj_set_width(app->document, LV_PCT(100));
    lv_obj_set_height(app->document, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(app->document, 16, 0);
    lv_obj_set_style_pad_row(app->document, 2, 0);
    lv_obj_set_style_border_width(app->document, 0, 0);
    lv_obj_set_style_bg_opa(app->document, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(app->document, LV_FLEX_FLOW_COLUMN);
    lv_obj_align(app->document, LV_ALIGN_TOP_MID, 0, 28);
    render_markdown(app);

    lv_obj_t *status = lv_obj_create(app->screen);
    lv_obj_set_size(status, LV_PCT(100), STATUS_HEIGHT);
    lv_obj_set_flex_flow(status, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(status, 16, 0);
    style_panel(status, app->theme.chrome, app->theme.line);
    app->status = make_label(status,
        "Markdown · 临时工作区样本 · 只读排版实验", app->theme.muted);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous_instance,
                    PWSTR command_line, int show_command)
{
    (void)instance;
    (void)previous_instance;
    (void)command_line;
    (void)show_command;
    VerseApp app = {0};
    if (!load_sample(&app)) {
        MessageBoxW(NULL, L"无法读取临时工作区中的雨后手记副本。",
                    L"Verse · Markdown", MB_ICONERROR | MB_OK);
        return 1;
    }
    lv_init();
    app.display = lv_windows_create_display(
        L"Verse · 雨后手记", WINDOW_WIDTH, WINDOW_HEIGHT, 100, false, false);
    if (app.display == NULL) {
        return 1;
    }
    lv_lock();
    if (lv_windows_acquire_pointer_indev(app.display) == NULL ||
        lv_windows_acquire_keypad_indev(app.display) == NULL) {
        lv_unlock();
        return 1;
    }
    app.screen = lv_screen_active();
    app.dark = false;
    rebuild(&app);
    lv_obj_invalidate(app.screen);
    lv_unlock();

    for (;;) {
        lv_lock();
        if (lv_display_get_next(NULL) == NULL) {
            lv_unlock();
            break;
        }
        uint32_t wait_ms = lv_timer_handler();
        lv_unlock();
        if (wait_ms == LV_NO_TIMER_READY) {
            wait_ms = 33;
        }
        lv_sleep_ms(wait_ms);
    }
    return 0;
}
