add_library(verse_recovery STATIC
    ../recovery.c
)
target_include_directories(verse_recovery PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${PROJECT_SOURCE_DIR}/include
)
target_link_libraries(verse_recovery PUBLIC aether_markdown_document)
target_compile_features(verse_recovery PUBLIC c_std_17)
target_link_libraries(verse_recovery PRIVATE shell32 ole32)
if(MSVC)
    target_compile_options(verse_recovery PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(verse_recovery PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow
        -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror)
endif()
