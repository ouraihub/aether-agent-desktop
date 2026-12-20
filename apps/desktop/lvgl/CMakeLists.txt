if(NOT WIN32)
    message(STATUS "Verse LVGL frontend requires Windows")
    return()
endif()

set(verse_sample_workspace "${CMAKE_CURRENT_BINARY_DIR}/workspace")
file(MAKE_DIRECTORY "${verse_sample_workspace}")
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/verse_sample.md"
    "${verse_sample_workspace}/verse_sample.md"
    COPYONLY
)
# Embed the isolated fixture, never an absolute path into a developer's tree.
file(READ "${verse_sample_workspace}/verse_sample.md" sample HEX)
string(REGEX REPLACE "(..)" "0x\\1," sample "${sample}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/sample.h"
    CONTENT "static const unsigned char sample[] = { @sample@ 0 };\n" @ONLY)
include(palettes.cmake)

add_library(verse_mermaid STATIC
    mermaid_dispatch.c mermaid_svg.c mermaid_theme.c
    mermaid_flow_parse.c mermaid_flow_style.c mermaid_flow_layout.c
    mermaid_flow_render.c mermaid_sequence_parse.c
    mermaid_sequence.c mermaid_class.c mermaid_state.c mermaid_er.c
    mermaid_gantt.c mermaid_journey.c mermaid_timeline.c mermaid_mindmap.c
    mermaid_quadrant.c mermaid_gitgraph.c mermaid_pie.c)
target_include_directories(verse_mermaid PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(verse_mermaid PUBLIC aether_lvgl PRIVATE aether_yyjson)
target_compile_options(verse_mermaid PRIVATE /W4 /WX /utf-8)

add_executable(verse_lvgl WIN32
    verse_lvgl.c entry.c window.c window_render.c dialogs.c file_tools.c editor.c
    shell.c menu.c menu_shortcuts.c paragraph.c
    markdown.c code_block.c formula.c formula_view.c inline.c fonts.c palettes.c
    paper.c paper_input.c drafts.c find.c
    format.c document_page.c editor_toolbar.c icons.c dialog_toolbar.c table_toolbar.c
    table_picker.c table_view.c)
set_target_properties(verse_lvgl PROPERTIES OUTPUT_NAME "verse-lvgl")
if(BUILD_TESTING)
    add_executable(verse_test ${PROJECT_SOURCE_DIR}/tests/e2e/verse_test.c)
    target_include_directories(verse_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(verse_test PRIVATE
        aether_markdown_document aether_markdown_storage verse_recovery)
    target_compile_options(verse_test PRIVATE /W4 /WX /utf-8)
    set_target_properties(verse_test PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_test(NAME verse_document_roundtrip COMMAND verse_test)
    add_executable(verse_palettes ${PROJECT_SOURCE_DIR}/tests/e2e/verse_palettes.c
        palettes.c)
    target_include_directories(verse_palettes PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}
        ${PROJECT_SOURCE_DIR}/include)
    target_link_libraries(verse_palettes PRIVATE aether_lvgl)
    target_compile_options(verse_palettes PRIVATE /W4 /WX /utf-8)
    set_target_properties(verse_palettes PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_test(NAME verse_palette_matrix COMMAND verse_palettes)
    foreach(test IN ITEMS mermaid mermaid_preview)
        add_executable(verse_${test}_test
            ${PROJECT_SOURCE_DIR}/tests/e2e/${test}_test.c)
        target_include_directories(verse_${test}_test PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/include)
        target_link_libraries(verse_${test}_test PRIVATE verse_mermaid)
        target_compile_options(verse_${test}_test PRIVATE /W4 /WX /utf-8)
        add_test(NAME verse_${test} COMMAND verse_${test}_test)
    endforeach()
endif()
target_include_directories(verse_lvgl PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(verse_lvgl PRIVATE
    aether_markdown_document aether_markdown_storage verse_recovery
    verse_application
    verse_mermaid aether_lvgl comdlg32 shell32 ole32 imm32)
# LVGL exposes its public headers through the integration target. Keep this
# explicit for the static target and for toolchains that do not propagate
# third-party include paths from an ALIAS target.
target_include_directories(verse_lvgl PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/lvgl/include)
target_compile_features(verse_lvgl PRIVATE c_std_17)
foreach(target IN ITEMS aether_markdown_document aether_markdown_storage
        verse_application verse_recovery verse_lvgl)
    target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
endforeach()
if(MSVC)
    # The portable toolchain's debug DLLs are not on a normal user's PATH.
    set_target_properties(verse_lvgl verse_recovery
        PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
