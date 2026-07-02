cmake_minimum_required(VERSION 3.16)

project(cpp_embedded_device_driver_simulator
    VERSION 1.0.0
    DESCRIPTION "C++20 embedded device driver simulator over a binary Unix socket protocol"
    LANGUAGES CXX)

option(EDDS_BUILD_CLI "Build the driver CLI application" ON)
option(EDDS_BUILD_TESTS "Build unit tests" ON)
option(EDDS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)

add_library(edds_driver STATIC
    src/crc32.cpp
    src/device_driver.cpp
    src/format.cpp
    src/logger.cpp
    src/protocol.cpp
    src/unix_socket_transport.cpp)

add_library(edds::driver ALIAS edds_driver)

target_include_directories(edds_driver
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>)

target_link_libraries(edds_driver PUBLIC Threads::Threads)

target_compile_options(edds_driver PRIVATE
    -Wall -Wextra -Wpedantic
    $<$<BOOL:${EDDS_WARNINGS_AS_ERRORS}>:-Werror>)

if(EDDS_BUILD_CLI)
    add_executable(edds_cli apps/edds_cli.cpp)
    target_link_libraries(edds_cli PRIVATE edds::driver)
    target_compile_options(edds_cli PRIVATE
        -Wall -Wextra -Wpedantic
        $<$<BOOL:${EDDS_WARNINGS_AS_ERRORS}>:-Werror>)
endif()

if(EDDS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

install(TARGETS edds_driver
    EXPORT eddsTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)
