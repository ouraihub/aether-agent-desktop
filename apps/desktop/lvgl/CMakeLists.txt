if(NOT WIN32)
    message(STATUS "Aether Inkora LVGL experiment is Windows-only")
    return()
endif()

set(inkora_workspace "${CMAKE_CURRENT_BINARY_DIR}/workspace")
file(MAKE_DIRECTORY "${inkora_workspace}")
configure_file(
    "${PROJECT_SOURCE_DIR}/docs/inkora-reference/雨后手记.md"
    "${inkora_workspace}/雨后手记.md"
    COPYONLY
)
# Embed the isolated fixture, never an absolute path into a developer's tree.
file(READ "${inkora_workspace}/雨后手记.md" sample HEX)
string(REGEX REPLACE "(..)" "0x\\1," sample "${sample}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/sample.h"
    CONTENT "static const unsigned char sample[] = { @sample@ 0 };\n" @ONLY)
include(palettes.cmake)

add_library(verse_documents STATIC notebook.c)
add_library(verse_storage STATIC files_win32.c recovery.c)
target_link_libraries(verse_storage PRIVATE verse_documents)
add_executable(aether_inkora_lvgl WIN32
    verse.c window.c dialogs.c editor.c shell.c markdown.c inline.c fonts.c palettes.c
    paper.c paper_input.c drafts.c)
if(BUILD_TESTING)
    add_executable(verse_test ${PROJECT_SOURCE_DIR}/tests/e2e/verse_test.c)
    target_include_directories(verse_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(verse_test PRIVATE verse_documents verse_storage)
    target_compile_options(verse_test PRIVATE /W4 /WX /utf-8)
    set_target_properties(verse_test PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_test(NAME verse_document_roundtrip COMMAND verse_test)
    add_executable(verse_palettes ${PROJECT_SOURCE_DIR}/tests/e2e/verse_palettes.c
        palettes.c)
    target_include_directories(verse_palettes PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(verse_palettes PRIVATE aether_lvgl)
    target_compile_options(verse_palettes PRIVATE /W4 /WX /utf-8)
    set_target_properties(verse_palettes PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_test(NAME verse_palette_matrix COMMAND verse_palettes)
endif()
target_include_directories(aether_inkora_lvgl PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(aether_inkora_lvgl PRIVATE verse_documents verse_storage
    aether_lvgl comdlg32 shell32 ole32 imm32 dwmapi)
target_compile_features(aether_inkora_lvgl PRIVATE c_std_17)
foreach(target IN ITEMS verse_documents verse_storage aether_inkora_lvgl)
    target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
endforeach()
if(MSVC)
    # The portable toolchain's debug DLLs are not on a normal user's PATH.
    set_target_properties(lvgl verse_documents verse_storage aether_inkora_lvgl PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
