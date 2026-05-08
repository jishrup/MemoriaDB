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
 * @brief Stores the result of benchmark dataset population.
 */
struct PopulateResult
{
    bool success {true};          // Whether benchmark data population succeeded.
    std::string error_message {}; // Human-readable failure reason.
};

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
 * @brief Builds a deterministic query vector for benchmark use.
 *
 * @param dimension Vector dimension.
 * @return std::vector<float> Query vector.
 */
std::vector<float> MakeQueryVector(std::size_t dimension)
{
    std::vector<float> query_vector(dimension, 0.0F);

    for (std::size_t index = 0; index < dimension; index++)
    {
        query_vector[index] = static_cast<float>((index % 7) + 1) * 0.1F;
    }

    return query_vector;
}

/**
 * @brief Builds a deterministic embedding vector for benchmark use.
 *
 * @param dimension Vector dimension.
 * @param seed Seed used to vary the vector.
 * @return std::vector<float> Embedding vector.
 */
std::vector<float> MakeEmbeddingVector(std::size_t dimension, std::size_t seed)
{
    std::vector<float> embedding_vector(dimension, 0.0F);

    for (std::size_t index = 0; index < dimension; index++)
    {
        embedding_vector[index] = static_cast<float>(((index + seed) % 11) + 1) * 0.05F;
    }

    return embedding_vector;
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
 * @brief Builds benchmark data directory path.
 *
 * @param benchmark_name Benchmark scenario name.
 * @param num_records Number of records.
 * @param dimension Embedding dimension.
 * @return std::filesystem::path Benchmark data directory.
 */
std::filesystem::path MakeBenchmarkPath(const std::string& benchmark_name,
                                        std::size_t num_records,
                                        std::size_t dimension)
{
    return "benchmark_data/" + benchmark_name + "_" +
           std::to_string(num_records) + "_" +
           std::to_string(dimension);
}

/**
 * @brief Inserts synthetic content and embedding records through MemoryWriter.
 *
 * This mirrors the in-memory query benchmark dataset so Phase 1 and Phase 1.5
 * query results are comparable.
 *
 * @param writer Public write API.
 * @param num_records Number of content and embedding pairs to insert.
 * @param dimension Embedding dimension.
 * @return PopulateResult Population status and optional failure reason.
 */
PopulateResult PopulateStores(memoriadb::api::MemoryWriter& writer,
                              std::size_t num_records,
                              std::size_t dimension)
{
    for (std::size_t record_index = 0; record_index < num_records; record_index++)
    {
        memoriadb::core::ContentRecord content_record;
        content_record.content_id = 0;
        content_record.tenant_id = "tenant_1";
        content_record.app_id = "app_1";
        content_record.agent_id = "agent_1";
        content_record.user_id = "user_1";
        content_record.session_id = "session_1";
        content_record.external_object_id = "content_" + std::to_string(record_index + 1);
        content_record.modality = (record_index % 2 == 0)
                                      ? memoriadb::core::Modality::Text
                                      : memoriadb::core::Modality::Document;
        content_record.raw_text = "Synthetic content record " + std::to_string(record_index + 1);
        content_record.blob_ref = std::nullopt;
        content_record.metadata["project"] = (record_index % 2 == 0) ? "memoriadb" : "other_project";
        content_record.metadata["type"] = (record_index % 3 == 0) ? "design" : "notes";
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

        const memoriadb::core::Status content_status = writer.AppendContentRecord(content_record);

        if (!content_status.IsOk())
        {
            return
            {
                false,
                "Failed to append content record at index " + std::to_string(record_index)
            };
        }

        memoriadb::core::EmbeddingRecord embedding_record;
        embedding_record.embedding_id = 0;
        embedding_record.content_id = content_record.content_id;
        embedding_record.embedding_space_id = "test_space";
        embedding_record.embedding_model = "test_model";
        embedding_record.dimension = static_cast<std::uint32_t>(dimension);
        embedding_record.distance_metric = memoriadb::core::DistanceMetric::Cosine;
        embedding_record.modality_projection = "text";
        embedding_record.source_field = "raw_text";
        embedding_record.vector = MakeEmbeddingVector(dimension, record_index);
        embedding_record.created_at = content_record.created_at;

        const memoriadb::core::Status embedding_status = writer.AppendEmbeddingRecord(embedding_record);

        if (!embedding_status.IsOk())
        {
            return
            {
                false,
                "Failed to append embedding record at index " + std::to_string(record_index) +
                ", content_id=" + std::to_string(content_record.content_id)
            };
        }
    }

    const memoriadb::core::Status flush_status = writer.Flush();

    if (!flush_status.IsOk())
    {
        return{false, "Failed to flush writer after file-backed query benchmark population."};
    }

    return {true, ""};
}

/**
 * @brief Builds a base query request for benchmark use.
 *
 * @param dimension Embedding dimension.
 * @return memoriadb::query::QueryRequest Prepared query request.
 */
memoriadb::query::QueryRequest MakeBaseRequest(std::size_t dimension)
{
    memoriadb::query::QueryRequest request;
    request.query_vector = MakeQueryVector(dimension);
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
 * @brief Creates file-backed stores, populates them, then reloads stores for query benchmarking.
 *
 * This models Phase 1.5 behavior:
 * - write records to append-only files
 * - destroy runtime state
 * - rebuild indexes from disk
 * - benchmark query execution over reloaded stores
 *
 * @param benchmark_name Benchmark scenario name used for isolated data path.
 * @param num_records Number of records.
 * @param dimension Embedding dimension.
 * @param content_store Output reloaded content store.
 * @param embedding_store Output reloaded embedding store.
 * @param root_path Output benchmark root path for cleanup.
 * @param error_message Output setup error message if population fails.
 */
void PrepareReloadedFileBackedStores(const std::string& benchmark_name,
                                     std::size_t num_records,
                                     std::size_t dimension,
                                     std::unique_ptr<memoriadb::storage::ContentStore>& content_store,
                                     std::unique_ptr<memoriadb::storage::EmbeddingStore>& embedding_store,
                                     std::filesystem::path& root_path,
                                     std::string& error_message)
{
    root_path = MakeBenchmarkPath(benchmark_name, num_records, dimension);
    RemoveDirectoryIfExists(root_path);

    const memoriadb::storage::FileStoreConfig config = MakeFileStoreConfig(root_path);

    {
        auto write_content_store = memoriadb::storage::StorageFactory::CreateContentStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                          "tenant_1",
                                                                                          config);

        auto write_embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                              "tenant_1",
                                                                                              config);

        auto write_relationship_store = memoriadb::storage::StorageFactory::CreateRelationshipStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                                    "tenant_1",
                                                                                                    config);

        if (!write_content_store || !write_embedding_store || !write_relationship_store)
        {
            error_message = "Failed to create file-backed benchmark write stores.";
            content_store.reset();
            embedding_store.reset();
            return;
        }

        memoriadb::api::AtomicIdGenerator id_generator;

        memoriadb::api::MemoryWriter writer(*write_content_store,
                                            *write_embedding_store,
                                            *write_relationship_store,
                                            id_generator);

        const PopulateResult populate_result = PopulateStores(writer, num_records, dimension);

        if (!populate_result.success)
        {
            error_message = populate_result.error_message;
            content_store.reset();
            embedding_store.reset();
            return;
        }
    }

    // Reopen stores to benchmark the restart/rebuild-backed query path.
    content_store = memoriadb::storage::StorageFactory::CreateContentStore(memoriadb::storage::StorageMode::FileBacked,
                                                                           "tenant_1",
                                                                           config);

    embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(memoriadb::storage::StorageMode::FileBacked,
                                                                               "tenant_1",
                                                                               config);

    if (!content_store || !embedding_store)
    {
        error_message = "Failed to create reloaded file-backed benchmark stores.";
        content_store.reset();
        embedding_store.reset();
        return;
    }
}

/**
 * @brief Runs one file-backed query benchmark scenario.
 *
 * @param state Google Benchmark state.
 * @param benchmark_name Benchmark scenario name.
 * @param configure_request Function that mutates the base request for the scenario.
 */
template <typename ConfigureRequestFn>
void RunFileBackedQueryBenchmark(benchmark::State& state,
                                 const std::string& benchmark_name,
                                 ConfigureRequestFn configure_request)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    std::unique_ptr<memoriadb::storage::ContentStore> content_store;
    std::unique_ptr<memoriadb::storage::EmbeddingStore> embedding_store;
    std::filesystem::path root_path;
    std::string setup_error;

    PrepareReloadedFileBackedStores(benchmark_name,
                                    num_records,
                                    dimension,
                                    content_store,
                                    embedding_store,
                                    root_path,
                                    setup_error);

    if (!content_store || !embedding_store)
    {
        state.SkipWithError(setup_error.empty()
                                ? "Failed to populate file-backed benchmark stores."
                                : setup_error.c_str());

        RemoveDirectoryIfExists(root_path);
        return;
    }

    memoriadb::query::QueryEngineImpl query_engine(*content_store, *embedding_store);

    memoriadb::query::QueryRequest request = MakeBaseRequest(dimension);
    configure_request(request, num_records);

    for (auto _ : state)
    {
        memoriadb::api::SearchResult result = query_engine.Search(request);
        benchmark::DoNotOptimize(result);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));

    RemoveDirectoryIfExists(root_path);
}

}  // namespace

/**
 * @brief Benchmarks file-backed end-to-end query execution with no additional filters.
 *
 * The stores are populated, closed, reopened, and then queried to measure
 * Phase 1.5 query behavior after restart.
 *
 * @param state Google Benchmark state.
 */
static void FileBackedQueryPureVectorBenchmark(benchmark::State& state)
{
    RunFileBackedQueryBenchmark(
        state,
        "file_backed_pure_vector",
        [](memoriadb::query::QueryRequest&, std::size_t)
        {
            // Pure vector benchmark uses the base request unchanged.
        });
}

/**
 * @brief Benchmarks file-backed query execution with metadata filtering.
 *
 * @param state Google Benchmark state.
 */
static void FileBackedQueryMetadataFilterBenchmark(benchmark::State& state)
{
    RunFileBackedQueryBenchmark(
        state,
        "file_backed_metadata",
        [](memoriadb::query::QueryRequest& request, std::size_t)
        {
            request.filters["project"] = "memoriadb";
            request.filters["type"] = "design";
        });
}

/**
 * @brief Benchmarks file-backed query execution with modality filtering.
 *
 * @param state Google Benchmark state.
 */
static void FileBackedQueryModalityFilterBenchmark(benchmark::State& state)
{
    RunFileBackedQueryBenchmark(
        state,
        "file_backed_modality",
        [](memoriadb::query::QueryRequest& request, std::size_t)
        {
            request.modality_scope = memoriadb::core::Modality::Text;
        });
}

/**
 * @brief Benchmarks file-backed query execution with timestamp filtering.
 *
 * @param state Google Benchmark state.
 */
static void FileBackedQueryTimeFilterBenchmark(benchmark::State& state)
{
    RunFileBackedQueryBenchmark(
        state,
        "file_backed_time",
        [](memoriadb::query::QueryRequest& request, std::size_t num_records)
        {
            request.time_range.start =
                1000 + static_cast<memoriadb::core::Timestamp>(num_records / 2);
            request.time_range.end =
                1000 + static_cast<memoriadb::core::Timestamp>(num_records - 1);
        });
}

/**
 * @brief Benchmarks file-backed query execution with metadata, modality, time, and recency ranking.
 *
 * @param state Google Benchmark state.
 */
static void FileBackedQueryHybridFilterBenchmark(benchmark::State& state)
{
    RunFileBackedQueryBenchmark(
        state,
        "file_backed_hybrid",
        [](memoriadb::query::QueryRequest& request, std::size_t num_records)
        {
            request.filters["project"] = "memoriadb";
            request.modality_scope = memoriadb::core::Modality::Text;
            request.time_range.start =
                1000 + static_cast<memoriadb::core::Timestamp>(num_records / 4);
            request.time_range.end =
                1000 + static_cast<memoriadb::core::Timestamp>(num_records - 1);
            request.ranking_options.prefer_recent = true;
        });
}

BENCHMARK(FileBackedQueryPureVectorBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(FileBackedQueryMetadataFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(FileBackedQueryModalityFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(FileBackedQueryTimeFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(FileBackedQueryHybridFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK_MAIN();