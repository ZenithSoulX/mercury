add_executable(
    order_book_tests
    order_book_tests.cpp
    lobster_parser_tests.cpp
    replay_tests.cpp
)

target_compile_definitions(order_book_tests PRIVATE
    MERCURY_TEST_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
)

target_link_libraries(
    order_book_tests
    PRIVATE
        mercury
        GTest::gtest_main
)

add_executable(
    memory_pool_tests
    memory_pool_tests.cpp
)

target_link_libraries(
    memory_pool_tests
    PRIVATE
        mercury
        GTest::gtest_main
)

add_executable(
    flat_order_map_tests
    flat_order_map_tests.cpp
)

target_link_libraries(
    flat_order_map_tests
    PRIVATE
        mercury
        GTest::gtest_main
)

include(GoogleTest)

gtest_discover_tests(order_book_tests)
gtest_discover_tests(memory_pool_tests)
gtest_discover_tests(flat_order_map_tests)