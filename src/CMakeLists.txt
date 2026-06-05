add_library(memoriadb
    api/id_generator.cpp
    api/memory_writer.cpp

    core/validation.cpp

    config/system_config.cpp

    query/distance_kernel.cpp
    query/query_engine_impl.cpp
    query/query_validation.cpp
    query/vector_block_builder.cpp
    query/vector_block_scan_executor.cpp
    query/vector_block_statistics.cpp
    query/vector_scan.cpp 
    query/vector_scan_partition.cpp
    query/vector_scan_planner.cpp
    query/vector_scan_result_merger.cpp

    storage/common/storage_factory.cpp

    storage/disk/append_only_file_content_store.cpp
    storage/disk/append_only_file_embedding_store.cpp
    storage/disk/append_only_file_relationship_store.cpp
    storage/disk/byte_buffer_reader.cpp
    storage/disk/byte_buffer_writer.cpp
    storage/disk/file_format.cpp
    storage/disk/segment_write_buffer.cpp

    storage/memory/append_only_in_memory_content_store.cpp
    storage/memory/append_only_in_memory_embedding_store.cpp
    storage/memory/append_only_in_memory_relationship_store.cpp
)

target_include_directories(memoriadb
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(memoriadb
    PUBLIC
        cxx_std_17
)