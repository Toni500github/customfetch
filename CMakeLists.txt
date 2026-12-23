cmake_minimum_required(VERSION 3.15)

project(customfetch VERSION 2.0.0 LANGUAGES C CXX)
set(PROJECT_VERSION_SUFFIX "-beta1")
set(PROJECT_FULL_VERSION "${PROJECT_VERSION}${PROJECT_VERSION_SUFFIX}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)
include(GNUInstallDirs)

# =============================================================================
# Options
# =============================================================================

# option() that an environment variable of the same name can override.
# https://github.com/libcpr/cpr/blob/5f47552/CMakeLists.txt#L39
macro(add_option OPTION_NAME OPTION_TEXT OPTION_DEFAULT)
    option(${OPTION_NAME} ${OPTION_TEXT} ${OPTION_DEFAULT})
    if(DEFINED ENV{${OPTION_NAME}})
        set(${OPTION_NAME} $ENV{${OPTION_NAME}})
    endif()
    message(STATUS "  ${OPTION_NAME}: ${${OPTION_NAME}}")
endmacro()

add_option(BUILD_TESTS "Build the tests (run with ctest)" OFF)
add_option(DISABLE_PLUGINS "Build without plugin support and cufetchpm" OFF)

# Arch-style default; Debian sets it empty, as the license goes into
# /usr/share/doc/customfetch/copyright there
set(CF_INSTALL_LICENSEDIR
    "${CMAKE_INSTALL_DATAROOTDIR}/licenses/${PROJECT_NAME}"
    CACHE STRING
    "Where to install the LICENSE file, relative to the prefix (empty to skip)"
)

# =============================================================================
# Toolchain
# =============================================================================

# Enables LTO in Release builds for each target given. Never on Windows, where a link mixing LTO and
# non-LTO objects hits GCC/MinGW bugs folding weak COMDAT symbols
function(enable_lto)
    if(WIN32)
        return()
    endif()
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(_flag -flto=auto)
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        set(_flag -flto)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set(_flag -flto=thin)
    else()
        return()
    endif()
    foreach(_target ${ARGN})
        target_compile_options(${_target} PRIVATE $<$<CONFIG:Release>:${_flag}>)
        target_link_options(${_target} PRIVATE $<$<CONFIG:Release>:${_flag}>)
    endforeach()
endfunction()

# The static libraries hold only GCC's LTO bytecode, which plain ar can't index
# unless binutils finds the LTO plugin by itself, so archive with gcc-ar
if(
    CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
    AND NOT WIN32
    AND CMAKE_CXX_COMPILER_AR
    AND CMAKE_CXX_COMPILER_RANLIB
)
    set(CMAKE_AR "${CMAKE_CXX_COMPILER_AR}")
    set(CMAKE_RANLIB "${CMAKE_CXX_COMPILER_RANLIB}")
endif()

set(CF_WARNING_FLAGS -Wall -Wextra -Wpedantic -Wno-unused-parameter)
set(CF_DEBUG_FLAGS $<$<CONFIG:Debug>:-ggdb3;-fno-omit-frame-pointer>)

# =============================================================================
# Dependencies
# =============================================================================
find_package(Threads REQUIRED)

# =============================================================================
# Generated sources
# =============================================================================

set(VERSION_HEADER ${CMAKE_CURRENT_SOURCE_DIR}/include/version.h)
set(VERSION_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/scripts/generateVersion.sh)

# It runs on every build, so a new commit or tag is picked up, and the script only rewrites the file when
# it changed. Through sh, since ninja on Windows runs commands with cmd /C, which opens a .sh with its file association
find_program(SH_EXECUTABLE sh)
if(NOT SH_EXECUTABLE)
    message(FATAL_ERROR "sh not found, it runs scripts/generateVersion.sh")
endif()
add_custom_target(
    generate_version
    COMMAND ${SH_EXECUTABLE} ${VERSION_SCRIPT}
    BYPRODUCTS ${VERSION_HEADER}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "Generating version header"
)

# The man page, with its @VERSION@ and @BRANCH@ filled in
execute_process(
    COMMAND git branch --show-current
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE BRANCH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
set(VERSION ${PROJECT_FULL_VERSION})
configure_file(
    docs/man/customfetch.1
    ${CMAKE_CURRENT_BINARY_DIR}/customfetch.1
    @ONLY
)

# =============================================================================
# rpath
# =============================================================================
if(APPLE)
    set(_rpath_origin "@loader_path")
else()
    set(_rpath_origin "$ORIGIN")
endif()

# Relative, so the install stays relocatable, and it follows
# CMAKE_INSTALL_LIBDIR, which is lib64 on Fedora/openSUSE and
# lib/<multiarch> on Debian
file(
    RELATIVE_PATH
    _bin_to_lib
    "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_LIBDIR}"
)
set(CF_INSTALL_RPATH "${_rpath_origin}/${_bin_to_lib}")

# =============================================================================
# Vendored libraries
# =============================================================================

# ---- fmt ----
add_library(fmt STATIC src/libs/fmt/os.cc src/libs/fmt/format.cc)
target_include_directories(fmt SYSTEM PUBLIC include/libs)
set_target_properties(
    fmt
    PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
)

# ---- tiny-process-library ----
if(WIN32)
    add_library(
        tiny-process-library
        STATIC
        src/libs/tiny-process-library/process.cpp
        src/libs/tiny-process-library/process_win.cpp
    )
    # MSYS2 builds run commands with sh
    if(MSYS)
        target_compile_definitions(
            tiny-process-library
            PUBLIC MSYS_PROCESS_USE_SH
        )
    endif()
else()
    add_library(
        tiny-process-library
        STATIC
        src/libs/tiny-process-library/process.cpp
        src/libs/tiny-process-library/process_unix.cpp
    )
endif()

if(MSVC)
    target_compile_definitions(
        tiny-process-library
        PRIVATE _CRT_SECURE_NO_WARNINGS
    )
else()
    target_compile_options(tiny-process-library PRIVATE -Wall -Wextra)
endif()
target_include_directories(
    tiny-process-library
    SYSTEM
    PUBLIC include/libs/tiny-process-library
)
target_link_libraries(tiny-process-library PUBLIC Threads::Threads)

# ---- dylib ----
file(GLOB DYLIB_SOURCES src/libs/dylib/*.cpp)
add_library(dylib STATIC ${DYLIB_SOURCES})
target_include_directories(dylib SYSTEM PUBLIC include/libs)
target_link_libraries(dylib PUBLIC ${CMAKE_DL_LIBS})
enable_lto(dylib)

# ---- single-source libraries, as objects ----
# toml++ keeps default visibility, so libcufetch.so exports its vtables and typeinfo to plugins
add_library(toml++ OBJECT src/libs/toml++.cpp)
target_include_directories(toml++ SYSTEM PUBLIC include/libs)
target_compile_definitions(toml++ PUBLIC TOML_HEADER_ONLY=0)

add_library(json OBJECT src/libs/json.cpp)
target_include_directories(json SYSTEM PUBLIC include/libs)

add_library(getopt_port OBJECT src/libs/getopt_port.c)
target_include_directories(getopt_port SYSTEM PUBLIC include/libs)

add_library(stb_image OBJECT src/libs/stb_image.c)
target_include_directories(stb_image SYSTEM PUBLIC include/libs)

# ---- shared by the vendored libraries ----
enable_lto(
    toml++
    json
    getopt_port
    stb_image
    tiny-process-library
)

# =============================================================================
# util, compiled once for libcufetch, which exports it to the binary and plugins, and for cufetchpm
# =============================================================================
file(GLOB UTIL_SOURCES CONFIGURE_DEPENDS src/util/*.cpp)

add_library(cf_util OBJECT ${UTIL_SOURCES})
enable_lto(cf_util)

target_include_directories(cf_util PUBLIC include)
target_include_directories(cf_util SYSTEM PUBLIC include/libs)
target_compile_definitions(cf_util PRIVATE $<$<CONFIG:Debug>:DEBUG=1>)
target_compile_options(cf_util PRIVATE ${CF_WARNING_FLAGS} ${CF_DEBUG_FLAGS})
target_link_libraries(cf_util PRIVATE fmt toml++ tiny-process-library)
set_target_properties(
    cf_util
    PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
)

# =============================================================================
# libcufetch, the library plugins link. Without plugins it's part of the binary
# =============================================================================
if(DISABLE_PLUGINS)
    set(_cufetch_type STATIC)
else()
    set(_cufetch_type SHARED)
endif()
add_library(
    cufetch
    ${_cufetch_type}
    libcufetch/cufetch.cc
    libcufetch/parser.cc
    libcufetch/eval.cc
)
enable_lto(cufetch)

target_include_directories(cufetch PUBLIC include)
target_include_directories(cufetch SYSTEM PUBLIC include/libs)
target_compile_definitions(cufetch PRIVATE $<$<CONFIG:Debug>:DEBUG=1>)
target_compile_options(cufetch PRIVATE ${CF_WARNING_FLAGS} ${CF_DEBUG_FLAGS})
target_link_libraries(cufetch PRIVATE cf_util fmt toml++ tiny-process-library)
set_target_properties(
    cufetch
    PROPERTIES
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
)

# =============================================================================
# customfetch executable
# =============================================================================
# Only the current platform's modules. Android (Termux) shares the /proc readers with Linux, and macOS the
# user modules.
include(CheckSymbolExists)
check_symbol_exists(__ANDROID__ "" CF_TARGET_ANDROID)
set(_modules src/core_modules)
if(CF_TARGET_ANDROID)
    file(GLOB CF_PLATFORM_MODULES CONFIGURE_DEPENDS ${_modules}/android/*.cc)
    list(
        APPEND CF_PLATFORM_MODULES
        ${_modules}/linux/cpu.cc
        ${_modules}/linux/disk.cc
        ${_modules}/linux/ram.cc
    )
elseif(APPLE)
    file(GLOB CF_PLATFORM_MODULES CONFIGURE_DEPENDS ${_modules}/macos/*.cc)
    list(
        APPEND CF_PLATFORM_MODULES
        ${_modules}/linux/user.cc
        ${_modules}/linux/utils/dewm.cc
        ${_modules}/linux/utils/term.cc
    )
else()
    file(
        GLOB CF_PLATFORM_MODULES
        CONFIGURE_DEPENDS
        ${_modules}/linux/*.cc
        ${_modules}/linux/utils/*.cc
    )
    # Only the headers. The modules dlopen() the libraries, so users can go without them
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(CF_DLOPENED REQUIRED gio-2.0 wayland-client)
endif()

file(GLOB CF_SOURCES CONFIGURE_DEPENDS src/*.cpp ${_modules}/*.cc)
list(APPEND CF_SOURCES ${CF_PLATFORM_MODULES})

add_executable(customfetch ${CF_SOURCES})
enable_lto(customfetch)
add_dependencies(customfetch generate_version)

target_include_directories(customfetch PRIVATE include)
target_include_directories(
    customfetch
    SYSTEM
    PRIVATE include/libs ${CF_DLOPENED_INCLUDE_DIRS}
)
# toml++'s compiled part comes from libcufetch.so
target_compile_definitions(
    customfetch
    PRIVATE
        VERSION="${PROJECT_FULL_VERSION}"
        TOML_HEADER_ONLY=0
        $<$<CONFIG:Debug>:DEBUG=1>
        $<$<BOOL:${DISABLE_PLUGINS}>:DISABLE_PLUGINS>
)
target_compile_options(
    customfetch
    PRIVATE ${CF_WARNING_FLAGS} ${CF_DEBUG_FLAGS}
)
target_link_libraries(
    customfetch
    PRIVATE
        cufetch
        fmt
        json
        getopt_port
        stb_image
        tiny-process-library
        dylib
        Threads::Threads
)
set_target_properties(
    customfetch
    PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        INSTALL_RPATH "${CF_INSTALL_RPATH}"
)

add_custom_command(
    TARGET customfetch
    POST_BUILD
    COMMAND
        ${CMAKE_COMMAND} -E create_symlink $<TARGET_FILE_NAME:customfetch>
        ${CMAKE_CURRENT_BINARY_DIR}/cufetch
)

# =============================================================================
# cufetchpm (customfetch plugin manager CLI)
# =============================================================================
if(NOT DISABLE_PLUGINS)
    add_executable(
        cufetchpm
        cufetchpm/src/main.cpp
        cufetchpm/src/manifest.cpp
        cufetchpm/src/plugin_manager.cpp
        cufetchpm/src/state_manager.cpp
    )
    enable_lto(cufetchpm)
    add_dependencies(cufetchpm generate_version)

    target_include_directories(cufetchpm PRIVATE cufetchpm/include include)
    target_include_directories(cufetchpm SYSTEM PRIVATE include/libs)
    target_compile_definitions(
        cufetchpm
        PRIVATE VERSION="${PROJECT_FULL_VERSION}" $<$<CONFIG:Debug>:DEBUG=1>
    )
    target_compile_options(
        cufetchpm
        PRIVATE ${CF_WARNING_FLAGS} ${CF_DEBUG_FLAGS}
    )
    target_link_libraries(
        cufetchpm
        PRIVATE
            cf_util
            fmt
            toml++
            getopt_port
            tiny-process-library
            Threads::Threads
    )
    set_target_properties(
        cufetchpm
        PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
    )
endif()

# =============================================================================
# Tests
# =============================================================================
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# =============================================================================
# Install
# =============================================================================
install(TARGETS customfetch RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/cufetch
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(NOT DISABLE_PLUGINS)
    install(
        TARGETS cufetchpm cufetch
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )

    # What plugins build against. fmt and toml++ go next to the headers that include them
    install(
        DIRECTORY include/libcufetch/ include/libs/fmt
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libcufetch
    )
    install(
        FILES include/libs/toml++.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libcufetch
    )
    install(
        FILES
            include/util/color.hpp
            include/util/context.hpp
            include/util/result.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libcufetch/util
    )
    install(
        FILES $<TARGET_FILE:fmt>
        DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RENAME libcufetch-fmt.a
    )
endif()

install(
    DIRECTORY assets/ascii/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/ascii
)
install(
    DIRECTORY examples/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/examples
)
install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/customfetch.1
    DESTINATION ${CMAKE_INSTALL_MANDIR}/man1
)

if(CF_INSTALL_LICENSEDIR)
    install(FILES LICENSE DESTINATION ${CF_INSTALL_LICENSEDIR})
endif()

# =============================================================================
# Uninstall
# =============================================================================
if(NOT TARGET uninstall)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake_uninstall.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake"
        IMMEDIATE
        @ONLY
    )

    add_custom_target(
        uninstall
        COMMAND
            ${CMAKE_COMMAND} -P
            ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake
    )
endif()
