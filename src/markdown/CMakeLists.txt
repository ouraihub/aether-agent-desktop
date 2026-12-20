add_library(aether_markdown_document STATIC
    document.c math.c math_array.c math_boxes.c math_symbols.c
    table.c table_insert.c table_syntax.c
    inline.c inline_chars.c inline_edit.c)

if(BUILD_TESTING)
    foreach(slice IN ITEMS document inline math)
        set(test_target aether_markdown_${slice}_test)
        add_executable(${test_target} ${PROJECT_SOURCE_DIR}/tests/markdown/${slice}_test.c)
        target_link_libraries(${test_target} PRIVATE aether_markdown_document)
        target_compile_features(${test_target} PRIVATE c_std_17)
        add_test(NAME ${test_target} COMMAND ${test_target})
        if(MSVC)
            target_compile_options(${test_target} PRIVATE /W4 /WX /utf-8)
            set_target_properties(${test_target} PROPERTIES
                MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        else()
            target_compile_options(${test_target} PRIVATE
                -Wall -Wextra -Wpedantic -Wconversion -Wshadow
                -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror)
        endif()
    endforeach()
endif()

target_include_directories(aether_markdown_document
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)
target_compile_features(aether_markdown_document PUBLIC c_std_17)

if(MSVC)
    target_compile_options(aether_markdown_document PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(aether_markdown_document PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow
        -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror)
endif()

if(WIN32)
    add_library(aether_markdown_storage STATIC storage_win32.c encoding_win32.c)
    target_include_directories(aether_markdown_storage
        PUBLIC
            ${PROJECT_SOURCE_DIR}/include
    )
    target_link_libraries(aether_markdown_storage
        PUBLIC aether_markdown_document
        PRIVATE shell32 ole32)
    target_compile_features(aether_markdown_storage PUBLIC c_std_17)
    if(MSVC)
        target_compile_options(aether_markdown_storage PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(aether_markdown_storage PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wshadow
            -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror)
    endif()
endif()
if(WIN32 AND BUILD_TESTING)
    add_executable(aether_markdown_encoding_test
        ${PROJECT_SOURCE_DIR}/tests/markdown/encoding_test.c)
    target_link_libraries(aether_markdown_encoding_test PRIVATE aether_markdown_storage)
    target_compile_features(aether_markdown_encoding_test PRIVATE c_std_17)
    add_test(NAME aether_markdown_encoding_test COMMAND aether_markdown_encoding_test)
    if(MSVC)
        target_compile_options(aether_markdown_encoding_test PRIVATE /W4 /WX /utf-8)
        set_target_properties(aether_markdown_encoding_test PROPERTIES
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()
