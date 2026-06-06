include(FetchContent)

FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.8.3.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googlebenchmark)

function(add_memoriadb_benchmark target_name source_file)
    add_executable(${target_name}
        ${source_file}
    )

    target_link_libraries(${target_name}
        PRIVATE
            memoriadb
            benchmark::benchmark
    )

    target_include_directories(${target_name}
        PRIVATE
            ${CMAKE_SOURCE_DIR}/src
    )
endfunction()

add_memoriadb_benchmark(vector_scan_benchmark
    vector_scan_benchmark.cpp
)

add_memoriadb_benchmark(query_engine_benchmark
    query_engine_benchmark.cpp
)

add_memoriadb_benchmark(file_backed_query_engine_benchmark
    file_backed_query_engine_benchmark.cpp
)

add_memoriadb_benchmark(file_backed_write_benchmark
    file_backed_write_benchmark.cpp
)

add_memoriadb_benchmark(storage_mode_end_to_end_benchmark
    storage_mode_end_to_end_benchmark.cpp
)

add_memoriadb_benchmark(distance_kernel_benchmark
    distance_kernel_benchmark.cpp
)

add_memoriadb_benchmark(vector_block_builder_benchmark
    vector_block_builder_benchmark.cpp
)

add_memoriadb_benchmark(vector_block_scan_executor_benchmark
    vector_block_scan_executor_benchmark.cpp
)