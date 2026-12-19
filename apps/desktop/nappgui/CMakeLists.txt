cmake_minimum_required(VERSION 3.20)
project(verse_nappgui LANGUAGES C)

set(NAPPGUI_ROOT "" CACHE PATH "NAppGUI source/build root")
if(NOT NAPPGUI_ROOT)
    message(FATAL_ERROR "Set NAPPGUI_ROOT to the configured NAppGUI SDK build root")
endif()
if(NOT NAPPGUI_SOURCE)
    set(NAPPGUI_SOURCE "${CMAKE_SOURCE_DIR}/../nappgui_src" CACHE PATH
        "NAppGUI source checkout")
endif()
get_filename_component(NAPPGUI_SOURCE "${NAPPGUI_SOURCE}" ABSOLUTE
    BASE_DIR "${CMAKE_SOURCE_DIR}")
set(NAPPGUI_INCLUDE "${NAPPGUI_SOURCE}/src")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(NAPPGUI_CONFIG "Debug")
else()
    set(NAPPGUI_CONFIG "Release")
endif()
if(WIN32)
    set(NAPPGUI_LIB "${NAPPGUI_ROOT}/${NAPPGUI_CONFIG}/lib")
    set(NAPPGUI_EXT "lib")
    add_compile_definitions(_WINDOWS)
else()
    set(NAPPGUI_LIB "${NAPPGUI_ROOT}/Release/lib")
    set(NAPPGUI_EXT "a")
endif()
if(NOT EXISTS "${NAPPGUI_INCLUDE}/nappgui.h")
    message(FATAL_ERROR "NAppGUI source headers not found: ${NAPPGUI_INCLUDE}")
endif()
if(NOT EXISTS "${NAPPGUI_SOURCE}/CMakeLists.txt")
    message(FATAL_ERROR "NAppGUI source checkout not found: ${NAPPGUI_SOURCE}")
endif()
if(NOT EXISTS "${NAPPGUI_LIB}/osapp.${NAPPGUI_EXT}")
    message(FATAL_ERROR "Build NAppGUI first; missing ${NAPPGUI_LIB}/osapp.${NAPPGUI_EXT}")
endif()

if(NOT WIN32)
    message(FATAL_ERROR "The NAppGUI Verse frontend currently requires Windows native dialogs and storage")
endif()
add_compile_definitions(_WINDOWS)

add_executable(verse_nappgui WIN32 verse_nappgui.c)
target_include_directories(verse_nappgui PRIVATE
    "${NAPPGUI_INCLUDE}")
target_link_libraries(verse_nappgui PRIVATE
    aether_markdown_document aether_markdown_storage verse_application)
if(WIN32)
    target_link_libraries(verse_nappgui PRIVATE
        comctl32 gdiplus shlwapi ws2_32 uxtheme ole32
        "${NAPPGUI_LIB}/osapp.lib"
        "${NAPPGUI_LIB}/gui.lib"
        "${NAPPGUI_LIB}/osgui.lib"
        "${NAPPGUI_LIB}/draw2d.lib"
        "${NAPPGUI_LIB}/geom2d.lib"
        "${NAPPGUI_LIB}/core.lib"
        "${NAPPGUI_LIB}/osbs.lib"
        "${NAPPGUI_LIB}/sewer.lib"
        "${NAPPGUI_SOURCE}/src/osgui/win/depend/x64/WebView2LoaderStatic.lib"
        version.lib)
    set_target_properties(verse_nappgui PROPERTIES
        OUTPUT_NAME "verse-nappgui"
        WIN32_EXECUTABLE TRUE)
endif()
if(MSVC)
    target_compile_options(verse_nappgui PRIVATE /W4 /utf-8)
    set_target_properties(verse_nappgui PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_compile_options(verse_nappgui PRIVATE -Wall -Wextra -Wpedantic)
endif()
