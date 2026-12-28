cmake_minimum_required(VERSION 3.25)
project(redis_cpp_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(project_warnings INTERFACE)
target_compile_options(project_warnings INTERFACE -Wall -Wextra -Werror)

add_library(kvcore STATIC src/buffer.cpp src/command.cpp src/event_loop.cpp src/fd.cpp src/keyspace.cpp src/net.cpp src/reply.cpp src/resp.cpp src/server.cpp)
target_include_directories(kvcore PUBLIC include)
target_link_libraries(kvcore PRIVATE project_warnings)

add_executable(redis-server src/main.cpp)
target_link_libraries(redis-server PRIVATE kvcore project_warnings)

add_executable(latency_bench bench/latency_bench.cpp)
target_link_libraries(latency_bench PRIVATE kvcore project_warnings)

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_subdirectory(tests)