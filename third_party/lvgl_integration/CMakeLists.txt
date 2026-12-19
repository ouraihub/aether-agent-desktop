# Project-owned LVGL 9.6.0 integration. The release tree is unchanged.
set(LV_BUILD_CONF_PATH
    "${CMAKE_CURRENT_LIST_DIR}/../lvgl_config/lv_conf.h"
    CACHE PATH "LVGL configuration for the Aether frontend" FORCE)
set(LV_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG ON CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
set(LV_USE_FIND_PACKAGE OFF CACHE BOOL "" FORCE)
set(LV_USE_PKG_CONFIG OFF CACHE BOOL "" FORCE)
set(LV_FETCH_DEPENDENCIES OFF CACHE BOOL "" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
set(LV_BUILD_LVGL_H_SIMPLE_INCLUDE ON CACHE BOOL "" FORCE)

add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../lvgl
    ${CMAKE_CURRENT_BINARY_DIR}/lvgl)

# The CMSIS pack and v9.6.0 tag carry this generated ThorVG header, but
# the loose release tree can omit it. Keep the replacement target-local.
set(thorvg_config_dir "${CMAKE_CURRENT_BINARY_DIR}/thorvg")
configure_file("${CMAKE_CURRENT_LIST_DIR}/../lvgl_config/thorvg_config.h"
    "${thorvg_config_dir}/config.h" COPYONLY)
target_include_directories(lvgl_thorvg PRIVATE "${thorvg_config_dir}")

# ThorVG v0.15.3 specifies C++14 in its upstream Meson build.
set_target_properties(lvgl_thorvg PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(lvgl PRIVATE TVG_STATIC)
    target_compile_definitions(lvgl_thorvg PRIVATE TVG_STATIC)
endif()

foreach(vendor_target IN ITEMS lvgl lvgl_thorvg)
    if(MSVC)
        target_compile_options(${vendor_target} PRIVATE /W0 /utf-8)
    else()
        target_compile_options(${vendor_target} PRIVATE -w)
    endif()
endforeach()

add_library(aether_lvgl ALIAS lvgl)
