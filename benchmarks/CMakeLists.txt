include(FetchContent)

FetchContent_Declare(
  googlebenchmark
  URL https://github.com/google/benchmark/archive/refs/tags/v1.8.3.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

set(BENCHMARK_ENABLE_TESTING OFF)
FetchContent_MakeAvailable(googlebenchmark)

add_executable(memoriadb_benchmarks
    vector_scan_benchmark.cpp
)

target_link_libraries(memoriadb_benchmarks
    PRIVATE
        memoriadb
        benchmark::benchmark
)

target_include_directories(memoriadb_benchmarks
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
)