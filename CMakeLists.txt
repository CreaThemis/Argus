cmake_minimum_required(VERSION 3.28)

project(Argus
    VERSION 0.1.0
    DESCRIPTION "Native network information management application core and CLI"
    LANGUAGES C
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ARGUS_BUILD_CLI "Build the Argus CLI executable" ON)
option(ARGUS_BUILD_TESTS "Build the Argus test suite" ON)

if(APPLE)
    set(ARGUS_PLATFORM "darwin")
elseif(WIN32)
    set(ARGUS_PLATFORM "windows")
elseif(UNIX)
    set(ARGUS_PLATFORM "linux")
else()
    message(FATAL_ERROR "Unsupported target platform for Argus")
endif()

add_library(argus_core STATIC
    core/src/argus_core.c
    platform/${ARGUS_PLATFORM}/src/argus_platform.c
)

add_library(Argus::Core ALIAS argus_core)

target_include_directories(argus_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core/include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/core/src
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/${ARGUS_PLATFORM}/include
)

target_compile_definitions(argus_core
    PRIVATE
        ARGUS_VERSION_STRING="${PROJECT_VERSION}"
)

if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(argus_core PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror=implicit-function-declaration
    )
endif()

if(ARGUS_BUILD_CLI)
    add_executable(argus_cli
        cli/main.c
    )
    set_target_properties(argus_cli PROPERTIES
        OUTPUT_NAME "argus-cli"
    )
    target_link_libraries(argus_cli PRIVATE Argus::Core)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(argus_cli PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()
endif()

if(ARGUS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
