#ifndef TVG_CONFIG_H
#define TVG_CONFIG_H

/* Based on src/libs/thorvg/config.h in the LVGL v9.6.0 tag and CMSIS pack.
 * LVGL parses toolbar SVGs; ThorVG only needs to rasterize their paths. */
#include <lvgl/lvgl.h>

#define THORVG_VERSION_STRING "0.15.3"
#define THORVG_SW_RASTER_SUPPORT 1

/* Loader guards in the bundled ThorVG sources test macro presence. */
#if LV_USE_LOTTIE
#define THORVG_SVG_LOADER_SUPPORT 1
#define THORVG_LOTTIE_LOADER_SUPPORT 1
#endif

#if LV_DRAW_SW_DRAW_UNIT_CNT > 1
#define THORVG_THREAD_SUPPORT
#endif

#endif
