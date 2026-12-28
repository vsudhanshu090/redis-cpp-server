include(GoogleTest)

add_executable(kv_tests smoke_test.cpp fd_test.cpp buffer_test.cpp resp_parser_test.cpp reply_test.cpp hash_map_test.cpp keyspace_test.cpp command_test.cpp event_loop_test.cpp net_test.cpp server_test.cpp)
target_link_libraries(kv_tests PRIVATE kvcore GTest::gtest_main project_warnings)

gtest_discover_tests(kv_tests)