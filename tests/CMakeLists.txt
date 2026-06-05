include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(googletest)

add_executable(memoriadb_tests
    config/system_config_test.cpp

    memory/smoke_query_engine_test.cpp

    disk/file_store_stats_test.cpp
    disk/segment_write_buffer_test.cpp
    disk/smoke_file_content_store_test.cpp
    disk/smoke_file_embedding_store_test.cpp
    disk/smoke_file_relationship_store_test.cpp
    disk/integration_file_store_restart_test.cpp

    integration/integration_storage_mode_query_flow_test.cpp

    query/distance_kernel_test.cpp
    query/vector_block_builder_test.cpp
    query/vector_block_scan_executor_test.cpp
    query/vector_block_statistics_test.cpp
    query/vector_scan_partition_test.cpp
    query/vector_scan_planner_test.cpp
    query/vector_scan_result_merger_test.cpp
    query/vector_scan_top_k_test.cpp
)

target_link_libraries(memoriadb_tests
    PRIVATE
        memoriadb
        gtest_main
)

target_include_directories(memoriadb_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
)

include(GoogleTest)
gtest_discover_tests(memoriadb_tests)