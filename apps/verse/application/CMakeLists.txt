add_library(verse_application STATIC verse_application.c)
target_include_directories(verse_application PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(verse_application PUBLIC
    aether_markdown_document aether_markdown_storage)
target_compile_features(verse_application PUBLIC c_std_17)
if(MSVC)
    target_compile_options(verse_application PRIVATE /W4 /WX /utf-8)
    set_target_properties(verse_application PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_compile_options(verse_application PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow
        -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror)
endif()

if(BUILD_TESTING)
    add_executable(verse_application_test
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/application/verse_application_test.c)
    target_link_libraries(verse_application_test PRIVATE verse_application)
    target_compile_features(verse_application_test PRIVATE c_std_17)
    if(MSVC)
        target_compile_options(verse_application_test PRIVATE /W4 /WX /utf-8)
        set_target_properties(verse_application_test PROPERTIES
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    else()
        target_compile_options(verse_application_test PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wshadow
            -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror)
    endif()
    add_test(NAME verse_application_test COMMAND verse_application_test)
endif()
