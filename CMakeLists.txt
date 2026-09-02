cmake_minimum_required(VERSION 3.16)

project(
    edds
    VERSION 1.0.0
    DESCRIPTION "Embedded Device Driver Showcase"
    LANGUAGES CXX
)

option(
    EDDS_WARNINGS_AS_ERRORS
    "Treat compiler warnings as errors"
    OFF
)

# ---------------------------------------------------------------------------
# Driver library
# ---------------------------------------------------------------------------

add_library(
    edds_driver
    src/crc32.cpp
    src/device_driver.cpp
    src/format.cpp
    src/logger.cpp
    src/protocol.cpp
    src/unix_socket_transport.cpp
)

add_library(
    edds::driver
    ALIAS edds_driver
)

target_include_directories(
    edds_driver
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(
    edds_driver
    PUBLIC
        cxx_std_17
)

target_compile_options(
    edds_driver
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        $<$<BOOL:${EDDS_WARNINGS_AS_ERRORS}>:-Werror>
)

# ---------------------------------------------------------------------------
# CLI application
# ---------------------------------------------------------------------------

add_executable(
    edds_cli
    apps/edds_cli.cpp
)

target_link_libraries(
    edds_cli
    PRIVATE
        edds::driver
)

target_compile_options(
    edds_cli
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        $<$<BOOL:${EDDS_WARNINGS_AS_ERRORS}>:-Werror>
)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

include(CTest)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()