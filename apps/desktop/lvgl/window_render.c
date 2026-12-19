#include "shell.h"

LRESULT window_print_client(VerseApp *app, HWND window, UINT msg,
                           WPARAM key, LPARAM data)
{
    if (msg == WM_PRINT) {
        CallWindowProcW(app->driver, window, msg, key, data & ~PRF_CLIENT);
    }
    RECT bounds;
    POINT point = {0};
    if (msg == WM_PRINT) {
        GetWindowRect(window, &bounds);
        ClientToScreen(window, &point);
        point.x -= bounds.left;
        point.y -= bounds.top;
    }
    /* Print the same direct-mode buffer the Windows driver flushes.
     * Screen DCs may contain occlusion, stale frames or another window. */
    lv_lock();
    lv_display_t *display = lv_display_get_default();
    lv_draw_buf_t *buffer = display ? lv_display_get_buf_active(display) : NULL;
    if (buffer && buffer->data && buffer->header.stride == 4 * buffer->header.w) {
        BITMAPINFO image = {0};
        image.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        image.bmiHeader.biWidth = (LONG)buffer->header.w;
        image.bmiHeader.biHeight = -(LONG)buffer->header.h;
        image.bmiHeader.biPlanes = 1;
        image.bmiHeader.biBitCount = 32;
        SetDIBitsToDevice((HDC)key, point.x, point.y, buffer->header.w,
                          buffer->header.h, 0, 0, 0, buffer->header.h,
                          buffer->data, &image, DIB_RGB_COLORS);
    }
    lv_unlock();
    return 0;
}
