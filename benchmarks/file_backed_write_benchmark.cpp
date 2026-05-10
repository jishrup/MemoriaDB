#include <benchmark/benchmark.h>

#include <filesystem>

#include "api/id_generator.hpp"
#include "api/memory_writer.hpp"
#include "storage/common/storage_factory.hpp"
#include "storage/common/storage_mode.hpp"
#include "storage/disk/append_only_file_content_store.hpp"
#include "storage/disk/append_only_file_embedding_store.hpp"
#include "storage/disk/append_only_file_relationship_store.hpp"
#include "storage/disk/file_store_config.hpp"
#include "storage/disk/file_store_stats.hpp"


namespace
{

void RemoveDirectory(const std::filesystem::path& path)
{
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
}

std::vector<float> MakeVector(std::size_t dimension)
{
    return std::vector<float>(dimension, 0.1F);
}

/**
 * @brief Computes append calls per physical flush.
 *
 * @param append_calls Number of logical append calls.
 * @param flush_calls Number of physical buffer flushes.
 * @return double Logical appends per flush.
 */
static double ComputeAppendsPerFlush(std::uint64_t append_calls, std::uint64_t flush_calls)
{
    if (flush_calls == 0)
    {
        return 0.0;
    }

    return static_cast<double>(append_calls) / static_cast<double>(flush_calls);
}

} // namespace

static void FileBackedWriteBenchmark(benchmark::State& state)
{
    const std::size_t dimension = state.range(0);

    const std::filesystem::path path = "benchmark_data/write_test";
    RemoveDirectory(path);

    memoriadb::storage::FileStoreConfig config;
    config.root_data_directory = path;

    auto content_store = memoriadb::storage::StorageFactory::CreateContentStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                "tenant_1",
                                                                                config);

    auto embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                    "tenant_1",
                                                                                    config);

    auto relationship_store = memoriadb::storage::StorageFactory::CreateRelationshipStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                          "tenant_1",
                                                                                          config);

    memoriadb::api::AtomicIdGenerator id_gen;

    memoriadb::api::MemoryWriter writer(*content_store,
                                         *embedding_store,
                                         *relationship_store,
                                         id_gen);

    for (auto _ : state)
    {
        memoriadb::core::ContentRecord content;
        content.content_id = 0;
        content.tenant_id = "tenant_1";
        content.app_id = "app_1";
        content.agent_id = "agent_1";
        content.user_id = "user_1";
        content.session_id = "session_1";
        content.external_object_id = "content";
        content.modality = memoriadb::core::Modality::Text;
        content.raw_text = "benchmark write";
        content.created_at = 100;
        content.updated_at = 100;
        content.version_number = 1;

        const memoriadb::core::Status content_status =  writer.AppendContentRecord(content);

        if (!content_status.IsOk())
        {
            state.SkipWithError("Failed to append content record.");
            break;
        }

        memoriadb::core::EmbeddingRecord emb;
        emb.embedding_id = 0;
        emb.content_id = content.content_id;
        emb.embedding_space_id = "test_space";
        emb.embedding_model = "model";
        emb.dimension = dimension;
        emb.distance_metric = memoriadb::core::DistanceMetric::Cosine;
        emb.vector = MakeVector(dimension);
        emb.created_at = 100;

        const memoriadb::core::Status embedding_status =  writer.AppendEmbeddingRecord(emb);

        if (!embedding_status.IsOk())
        {
            state.SkipWithError("Failed to append embedding record.");
            break;
        }

        memoriadb::core::Relationship relationship;
        relationship.source_content_id = content.content_id;
        relationship.target_content_id = content.content_id;
        relationship.relationship_type = "self_reference";
        relationship.created_at = 100;

        const memoriadb::core::Status relationship_status = writer.AppendRelationship(relationship);

        if (!relationship_status.IsOk())
        {
            state.SkipWithError("Failed to append relationship record.");
            break;
        }        
    }

    const memoriadb::core::Status flush_status = writer.Flush();

    if (!flush_status.IsOk())
    {
        state.SkipWithError("Failed to flush writer after write benchmark.");
    }

    // writer buffer stats
    const memoriadb::storage::FileStoreStats content_stats = static_cast<memoriadb::storage::AppendOnlyFileContentStore*>(content_store.get())->GetStats();
    const memoriadb::storage::FileStoreStats embedding_stats = static_cast<memoriadb::storage::AppendOnlyFileEmbeddingStore*>(embedding_store.get())->GetStats();
    const memoriadb::storage::FileStoreStats relationship_stats = static_cast<memoriadb::storage::AppendOnlyFileRelationshipStore*>(relationship_store.get())->GetStats();

    // content stats
    state.counters["content_append_calls"] = static_cast<double>(content_stats.write_buffer_stats.append_calls);
    state.counters["content_flush_calls"] = static_cast<double>(content_stats.write_buffer_stats.flush_calls);
    state.counters["content_written_bytes"] = static_cast<double>(content_stats.write_buffer_stats.written_bytes);
    state.counters["content_appends_per_flush"] = ComputeAppendsPerFlush(content_stats.write_buffer_stats.append_calls, content_stats.write_buffer_stats.flush_calls);
    state.counters["content_direct_writes"] = static_cast<double>(content_stats.write_buffer_stats.direct_write_calls);

    // embedding stats
    state.counters["embedding_append_calls"] = static_cast<double>(embedding_stats.write_buffer_stats.append_calls);
    state.counters["embedding_flush_calls"] = static_cast<double>(embedding_stats.write_buffer_stats.flush_calls);
    state.counters["embedding_written_bytes"] = static_cast<double>(embedding_stats.write_buffer_stats.written_bytes);
    state.counters["embedding_appends_per_flush"] = ComputeAppendsPerFlush(embedding_stats.write_buffer_stats.append_calls, embedding_stats.write_buffer_stats.flush_calls);
    state.counters["embedding_direct_writes"] = static_cast<double>(embedding_stats.write_buffer_stats.direct_write_calls);

    // relationship stats
    state.counters["relationship_append_calls"] = static_cast<double>(relationship_stats.write_buffer_stats.append_calls);
    state.counters["relationship_flush_calls"] = static_cast<double>(relationship_stats.write_buffer_stats.flush_calls);
    state.counters["relationship_written_bytes"] = static_cast<double>(relationship_stats.write_buffer_stats.written_bytes);
    state.counters["relationship_appends_per_flush"] = ComputeAppendsPerFlush(relationship_stats.write_buffer_stats.append_calls, relationship_stats.write_buffer_stats.flush_calls);
    state.counters["relationship_direct_writes"] = static_cast<double>(relationship_stats.write_buffer_stats.direct_write_calls);

    RemoveDirectory(path);
}

BENCHMARK(FileBackedWriteBenchmark)
    ->Arg(128)
    ->Arg(512);

BENCHMARK_MAIN();