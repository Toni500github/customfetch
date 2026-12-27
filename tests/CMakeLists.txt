add_library(catch2 STATIC catch2/catch_amalgamated.cpp)
target_include_directories(catch2 SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# main.cpp has its own main(), to set up g_config
target_compile_definitions(catch2 PRIVATE CATCH_AMALGAMATED_CUSTOM_MAIN)
# Catch2 also writes to logcat on Android
if(CF_TARGET_ANDROID)
    target_link_libraries(catch2 PUBLIC log)
endif()

add_executable(
    cufetch_tests
    main.cpp
    config.cpp
    parse.cpp
    registry.cpp
    util.cpp
    # Config is defined in the program, not in libcufetch.so
    ${CMAKE_SOURCE_DIR}/src/config.cpp
)
add_dependencies(cufetch_tests generate_version)
# They run customfetch. Not under QEMU, since the /proc/self/stat it makes up has no TTY
if(NOT APPLE AND NOT CF_TARGET_ANDROID AND NOT CMAKE_CROSSCOMPILING)
    target_sources(cufetch_tests PRIVATE display.cpp terminal.cpp)
    target_compile_definitions(
        cufetch_tests
        PRIVATE CUSTOMFETCH_PATH="$<TARGET_FILE:customfetch>"
    )
    add_dependencies(cufetch_tests customfetch)
endif()

target_include_directories(cufetch_tests PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_include_directories(
    cufetch_tests
    SYSTEM
    PRIVATE ${CMAKE_SOURCE_DIR}/include/libs
)
# toml++'s compiled part comes from libcufetch.so
target_compile_definitions(
    cufetch_tests
    PRIVATE TOML_HEADER_ONLY=0 $<$<CONFIG:Debug>:DEBUG=1>
)
target_compile_options(
    cufetch_tests
    PRIVATE ${CF_WARNING_FLAGS} ${CF_DEBUG_FLAGS}
)
target_link_libraries(
    cufetch_tests
    PRIVATE cufetch fmt tiny-process-library catch2 Threads::Threads
)

# In the order they're written, which keeps the log readable (Catch2 shuffles
# by default)
add_test(NAME cufetch_tests COMMAND cufetch_tests --order decl)
