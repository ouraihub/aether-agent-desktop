if(NOT WIN32)
    message(STATUS "Aether Verse LVGL experiment is Windows-only")
    return()
endif()

add_executable(aether_frontend_lvgl WIN32 frontend.c)
target_link_libraries(aether_frontend_lvgl PRIVATE aether_lvgl)
target_compile_features(aether_frontend_lvgl PRIVATE c_std_17)
target_compile_options(aether_frontend_lvgl PRIVATE /W4 /WX /utf-8)
set_target_properties(aether_frontend_lvgl PROPERTIES
    OUTPUT_NAME "aether_frontend_lvgl")

set(verse_workspace "${CMAKE_CURRENT_BINARY_DIR}/workspace")
file(MAKE_DIRECTORY "${verse_workspace}")
configure_file(
    "${PROJECT_SOURCE_DIR}/docs/inkora-reference/雨后手记.md"
    "${verse_workspace}/雨后手记.md"
    COPYONLY
)
file(TO_CMAKE_PATH "${verse_workspace}/雨后手记.md" verse_sample_path)

set(verse_generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${verse_generated_dir}")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/verse_font.cdata" verse_font_data)
file(WRITE "${verse_generated_dir}/verse_font.c" "${verse_font_data}")
set_source_files_properties(
    "${verse_generated_dir}/verse_font.c" PROPERTIES GENERATED TRUE)

add_executable(aether_verse_lvgl WIN32
    verse.c markdown.c "${verse_generated_dir}/verse_font.c")
target_link_libraries(aether_verse_lvgl PRIVATE aether_lvgl)
target_compile_features(aether_verse_lvgl PRIVATE c_std_17)
target_compile_options(aether_verse_lvgl PRIVATE /W4 /WX /utf-8)
target_compile_definitions(aether_verse_lvgl PRIVATE
    "AETHER_VERSE_SAMPLE_PATH=L\"${verse_sample_path}\"")
set_target_properties(aether_verse_lvgl PROPERTIES
    OUTPUT_NAME "aether_verse_lvgl")
