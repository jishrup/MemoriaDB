#include <benchmark/benchmark.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "api/id_generator.hpp"
#include "api/memory_writer.hpp"
#include "query/query_engine_impl.hpp"
#include "query/query_request.hpp"
#include "storage/common/storage_factory.hpp"
#include "storage/common/storage_mode.hpp"
#include "storage/disk/file_store_config.hpp"

namespace
{

/**
 * @brief Removes a directory recursively if it exists.
 *
 * @param path Directory path to remove.
 */
void RemoveDirectoryIfExists(const std::filesystem::path& path)
{
    std::error_code error_code;
    std::filesystem::remove_all(path, error_code);
}

/**
 * @brief Builds deterministic embedding/query vector.
 *
 * @param dimension Vector dimension.
 * @param seed Seed used to vary vector values.
 * @return std::vector<float> Deterministic vector.
 */
std::vector<float> MakeVector(std::size_t dimension, std::size_t seed)
{
    std::vector<float> vector(dimension, 0.0F);

    for (std::size_t index = 0; index < dimension; index++)
    {
        vector[index] = static_cast<float>(((index + seed) % 11) + 1) * 0.05F;
    }

    return vector;
}

/**
 * @brief Builds file store configuration for Phase 2 batched-write benchmarks.
 *
 * Benchmark runs intentionally disable per-append flushing so many logical
 * appends can be grouped into fewer physical writes. Durability is still forced
 * explicitly through MemoryWriter::Flush() at the end of each population phase.
 *
 * @param root_data_directory Root data directory.
 * @return memoriadb::storage::FileStoreConfig File store config.
 */
memoriadb::storage::FileStoreConfig MakeFileStoreConfig(const std::filesystem::path& root_data_directory)
{
    memoriadb::storage::FileStoreConfig config;
    config.root_data_directory = root_data_directory;
    config.max_segment_size_bytes = 64ULL * 1024ULL * 1024ULL;
    config.write_buffer_size_bytes = 256ULL * 1024ULL;
    config.flush_on_append = false;
    config.fsync_on_append = false;

    return config;
}

/**
 * @brief Builds content record for benchmark insertion.
 *
 * @param record_index Synthetic record index.
 * @return memoriadb::core::ContentRecord Content record.
 */
memoriadb::core::ContentRecord MakeContentRecord(std::size_t record_index)
{
    memoriadb::core::ContentRecord content_record;
    content_record.content_id = 0;
    content_record.tenant_id = "tenant_1";
    content_record.app_id = "app_1";
    content_record.agent_id = "agent_1";
    content_record.user_id = "user_1";
    content_record.session_id = "session_1";
    content_record.external_object_id = "content_" + std::to_string(record_index + 1);
    content_record.modality = memoriadb::core::Modality::Text;
    content_record.raw_text = "End-to-end benchmark content " + std::to_string(record_index + 1);
    content_record.blob_ref = std::nullopt;
    content_record.metadata["project"] = "memoriadb";
    content_record.metadata["benchmark"] = "end_to_end";
    content_record.created_at = static_cast<memoriadb::core::Timestamp>(1000 + record_index);
    content_record.updated_at = content_record.created_at;
    content_record.valid_from = std::nullopt;
    content_record.valid_to = std::nullopt;
    content_record.version_number = 1;
    content_record.supersedes_content_id = std::nullopt;
    content_record.importance_score = 0.5F;
    content_record.importance_source = "benchmark";
    content_record.pinned = false;
    content_record.access_count = 0;
    content_record.last_accessed_at = 0;

    return content_record;
}

/**
 * @brief Builds embedding record for benchmark insertion.
 *
 * @param content_id Linked content id.
 * @param record_index Synthetic record index.
 * @param dimension Embedding dimension.
 * @return memoriadb::core::EmbeddingRecord Embedding record.
 */
memoriadb::core::EmbeddingRecord MakeEmbeddingRecord(memoriadb::core::ContentId content_id,
                                                     std::size_t record_index,
                                                     std::size_t dimension)
{
    memoriadb::core::EmbeddingRecord embedding_record;
    embedding_record.embedding_id = 0;
    embedding_record.content_id = content_id;
    embedding_record.embedding_space_id = "test_space";
    embedding_record.embedding_model = "test_model";
    embedding_record.dimension = static_cast<std::uint32_t>(dimension);
    embedding_record.distance_metric = memoriadb::core::DistanceMetric::Cosine;
    embedding_record.modality_projection = "text";
    embedding_record.source_field = "raw_text";
    embedding_record.vector = MakeVector(dimension, record_index);
    embedding_record.created_at = static_cast<memoriadb::core::Timestamp>(1000 + record_index);

    return embedding_record;
}

/**
 * @brief Builds query request for benchmark search.
 *
 * @param dimension Query vector dimension.
 * @return memoriadb::query::QueryRequest Query request.
 */
memoriadb::query::QueryRequest MakeQueryRequest(std::size_t dimension)
{
    memoriadb::query::QueryRequest request;
    request.query_vector = MakeVector(dimension, 0);
    request.embedding_space_id = "test_space";
    request.dimension = static_cast<std::uint32_t>(dimension);
    request.distance_metric = memoriadb::core::DistanceMetric::Cosine;
    request.top_k = 10;
    request.tenant_id = "tenant_1";
    request.app_id = "app_1";
    request.agent_id = "agent_1";
    request.user_id = "user_1";
    request.session_id = "session_1";

    return request;
}

/**
 * @brief Inserts benchmark records through public MemoryWriter API.
 *
 * @param writer Public write API.
 * @param num_records Number of content + embedding pairs.
 * @param dimension Embedding dimension.
 * @return true If population succeeds.
 * @return false Otherwise.
 */
bool PopulateStores(memoriadb::api::MemoryWriter& writer,
                    std::size_t num_records,
                    std::size_t dimension)
{
    for (std::size_t record_index = 0; record_index < num_records; record_index++)
    {
        memoriadb::core::ContentRecord content_record = MakeContentRecord(record_index);

        const memoriadb::core::Status content_status = writer.AppendContentRecord(content_record);

        if (!content_status.IsOk())
        {
            return false;
        }

        memoriadb::core::EmbeddingRecord embedding_record = MakeEmbeddingRecord(content_record.content_id, record_index, dimension);

        const memoriadb::core::Status embedding_status = writer.AppendEmbeddingRecord(embedding_record);

        if (!embedding_status.IsOk())
        {
            return false;
        }
    }

    const memoriadb::core::Status flush_status = writer.Flush();

    if (!flush_status.IsOk())
    {
        return false;
    }

    return true;
}

/**
 * @brief Runs full write + search flow for a storage backend.
 *
 * This benchmark measures complete user-facing flow:
 * - create stores
 * - write records
 * - construct query engine
 * - execute search
 *
 * @param state Google Benchmark state.
 * @param mode Storage backend mode.
 */
void RunEndToEndBenchmark(benchmark::State& state,
                          memoriadb::storage::StorageMode mode)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    for (auto _ : state)
    {
        state.PauseTiming();

        const std::filesystem::path root_path = "benchmark_data/end_to_end_" +
                                                std::to_string(static_cast<int>(mode)) + "_" +
                                                std::to_string(num_records) + "_" +
                                                std::to_string(dimension);

        RemoveDirectoryIfExists(root_path);

        const memoriadb::storage::FileStoreConfig config = MakeFileStoreConfig(root_path);

        auto content_store = memoriadb::storage::StorageFactory::CreateContentStore(mode, "tenant_1", config);

        auto embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(mode, "tenant_1", config);

        auto relationship_store = memoriadb::storage::StorageFactory::CreateRelationshipStore(mode, "tenant_1", config);

        memoriadb::api::AtomicIdGenerator id_generator;

        memoriadb::api::MemoryWriter writer(*content_store,
                                            *embedding_store,
                                            *relationship_store,
                                            id_generator);

        memoriadb::query::QueryRequest request = MakeQueryRequest(dimension);

        state.ResumeTiming();

        const bool populated = PopulateStores(writer, num_records, dimension);

        if (!populated)
        {
            state.SkipWithError("Failed to populate stores.");
            break;
        }

        memoriadb::query::QueryEngineImpl query_engine(*content_store, *embedding_store);

        const memoriadb::api::SearchResult result = query_engine.Search(request);

        if (!result.status.IsOk())
        {
            state.SkipWithError("Search failed.");
            break;
        }

        benchmark::DoNotOptimize(result.response.results.data());
        benchmark::DoNotOptimize(result.response.results.size());

        state.PauseTiming();
        RemoveDirectoryIfExists(root_path);
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));
}

/**
 * @brief Runs file-backed write + restart + search flow.
 *
 * This benchmark measures the Phase 1.5 persistent user flow:
 * - write records
 * - destroy stores
 * - reopen stores from disk
 * - search reloaded data
 *
 * @param state Google Benchmark state.
 */
void RunFileBackedRestartEndToEndBenchmark(benchmark::State& state)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    for (auto _ : state)
    {
        state.PauseTiming();

        const std::filesystem::path root_path = "benchmark_data/end_to_end_restart_" +
                                                std::to_string(num_records) + "_" +
                                                std::to_string(dimension);

        RemoveDirectoryIfExists(root_path);

        const memoriadb::storage::FileStoreConfig config = MakeFileStoreConfig(root_path);

        memoriadb::query::QueryRequest request = MakeQueryRequest(dimension);

        state.ResumeTiming();

        {
            auto content_store = memoriadb::storage::StorageFactory::CreateContentStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                        "tenant_1",
                                                                                        config);

            auto embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                            "tenant_1",
                                                                                            config);

            auto relationship_store = memoriadb::storage::StorageFactory::CreateRelationshipStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                                  "tenant_1",
                                                                                                  config);

            memoriadb::api::AtomicIdGenerator id_generator;

            memoriadb::api::MemoryWriter writer(*content_store,
                                                *embedding_store,
                                                *relationship_store,
                                                id_generator);

            const bool populated = PopulateStores(writer, num_records, dimension);

            if (!populated)
            {
                state.SkipWithError("Failed to populate file-backed stores before restart.");
                break;
            }
        }

        auto reloaded_content_store = memoriadb::storage::StorageFactory::CreateContentStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                             "tenant_1",
                                                                                             config);

        auto reloaded_embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                                 "tenant_1",
                                                                                                 config);

        memoriadb::query::QueryEngineImpl query_engine(*reloaded_content_store, *reloaded_embedding_store);

        const memoriadb::api::SearchResult result = query_engine.Search(request);

        if (!result.status.IsOk())
        {
            state.SkipWithError("Search failed after restart.");
            break;
        }

        benchmark::DoNotOptimize(result.response.results.data());
        benchmark::DoNotOptimize(result.response.results.size());

        state.PauseTiming();
        RemoveDirectoryIfExists(root_path);
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));
}

}  // namespace

/**
 * @brief Benchmarks complete in-memory write + search flow.
 *
 * @param state Google Benchmark state.
 */
static void InMemoryEndToEndBenchmark(benchmark::State& state)
{
    RunEndToEndBenchmark(state, memoriadb::storage::StorageMode::InMemory);
}

/**
 * @brief Benchmarks complete file-backed write + search flow without restart.
 *
 * @param state Google Benchmark state.
 */
static void FileBackedEndToEndBenchmark(benchmark::State& state)
{
    RunEndToEndBenchmark(state, memoriadb::storage::StorageMode::FileBacked);
}

/**
 * @brief Benchmarks complete file-backed write + restart + search flow.
 *
 * @param state Google Benchmark state.
 */
static void FileBackedRestartEndToEndBenchmark(benchmark::State& state)
{
    RunFileBackedRestartEndToEndBenchmark(state);
}

BENCHMARK(InMemoryEndToEndBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(FileBackedEndToEndBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(FileBackedRestartEndToEndBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK_MAIN();