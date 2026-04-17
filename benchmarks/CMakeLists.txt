include(FetchContent)

FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.8.3.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

set(BENCHMARK_ENABLE_TESTING OFF)
FetchContent_MakeAvailable(googlebenchmark)

add_executable(vector_scan_benchmark
    vector_scan_benchmark.cpp
)

target_link_libraries(vector_scan_benchmark
    PRIVATE
        memoriadb
        benchmark::benchmark
)

target_include_directories(vector_scan_benchmark
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
)

add_executable(query_engine_benchmark
    query_engine_benchmark.cpp
)

target_link_libraries(query_engine_benchmark
    PRIVATE
        memoriadb
        benchmark::benchmark
)

target_include_directories(query_engine_benchmark
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
)