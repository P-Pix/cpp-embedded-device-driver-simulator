add_executable(
    edds_tests
    test_main.cpp
    protocol_tests.cpp
    driver_mock_tests.cpp
)

target_include_directories(
    edds_tests
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
    edds_tests
    PRIVATE
        edds::driver
)

target_compile_options(
    edds_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        $<$<BOOL:${EDDS_WARNINGS_AS_ERRORS}>:-Werror>
)

add_test(
    NAME edds_unit_tests
    COMMAND edds_tests
)