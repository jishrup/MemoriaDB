#include <benchmark/benchmark.h>

#include <string>
#include <vector>

#include "query/query_engine_impl.hpp"
#include "storage/append_only_in_memory_content_store.hpp"
#include "storage/append_only_in_memory_embedding_store.hpp"

namespace
{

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
 * @brief Inserts synthetic content and embedding records into the in-memory stores.
 *
 * This prepares a deterministic benchmark dataset so each run measures the same
 * logical workload.
 *
 * @param content_store Content store to populate.
 * @param embedding_store Embedding store to populate.
 * @param num_records Number of content and embedding pairs to insert.
 * @param dimension Embedding dimension.
 */
void PopulateStores(memoriadb::storage::AppendOnlyInMemoryContentStore& content_store,
                    memoriadb::storage::AppendOnlyInMemoryEmbeddingStore& embedding_store,
                    std::size_t num_records,
                    std::size_t dimension)
{
    for (std::size_t record_index = 0; record_index < num_records; record_index++)
    {
        memoriadb::core::ContentRecord content_record;
        content_record.content_id = static_cast<memoriadb::core::ContentId>(record_index + 1);
        content_record.tenant_id = "tenant_1";
        content_record.app_id = "app_1";
        content_record.agent_id = "agent_1";
        content_record.user_id = "user_1";
        content_record.session_id = "session_1";
        content_record.external_object_id = "content_" + std::to_string(record_index + 1);
        content_record.modality =
            (record_index % 2 == 0)
                ? memoriadb::core::Modality::Text
                : memoriadb::core::Modality::Document;
        content_record.raw_text = "Synthetic content record " + std::to_string(record_index + 1);
        content_record.metadata["project"] =
            (record_index % 2 == 0) ? "memoriadb" : "other_project";
        content_record.metadata["type"] =
            (record_index % 3 == 0) ? "design" : "notes";
        content_record.created_at =
            static_cast<memoriadb::core::Timestamp>(1000 + record_index);
        content_record.updated_at = content_record.created_at;
        content_record.version_number = 1;

        memoriadb::core::Status content_status =
            content_store.AppendContentRecord(content_record);
        benchmark::DoNotOptimize(content_status);

        memoriadb::core::EmbeddingRecord embedding_record;
        embedding_record.embedding_id =
            static_cast<memoriadb::core::EmbeddingId>(record_index + 1);
        embedding_record.content_id = content_record.content_id;
        embedding_record.embedding_space_id = "test_space";
        embedding_record.embedding_model = "test_model";
        embedding_record.dimension = static_cast<std::uint32_t>(dimension);
        embedding_record.distance_metric = memoriadb::core::DistanceMetric::Cosine;
        embedding_record.modality_projection = "text";
        embedding_record.source_field = "raw_text";
        embedding_record.vector = MakeEmbeddingVector(dimension, record_index);
        embedding_record.created_at = content_record.created_at;

        memoriadb::core::Status embedding_status =
            embedding_store.AppendEmbeddingRecord(embedding_record);
        benchmark::DoNotOptimize(embedding_status);
    }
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

}  // namespace

/**
 * @brief Benchmarks end-to-end query execution with no additional filters.
 *
 * Args:
 * - range(0): number of records
 * - range(1): embedding dimension
 *
 * @param state Google Benchmark state.
 */
static void QueryEnginePureVectorBenchmark(benchmark::State& state)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    memoriadb::storage::AppendOnlyInMemoryContentStore content_store;
    memoriadb::storage::AppendOnlyInMemoryEmbeddingStore embedding_store;
    PopulateStores(content_store, embedding_store, num_records, dimension);

    memoriadb::query::QueryEngineImpl query_engine(content_store, embedding_store);
    memoriadb::query::QueryRequest request = MakeBaseRequest(dimension);

    for (auto _ : state)
    {
        memoriadb::api::SearchResult result = query_engine.Search(request);
        benchmark::DoNotOptimize(result);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));
}

/**
 * @brief Benchmarks end-to-end query execution with metadata filtering.
 *
 * Args:
 * - range(0): number of records
 * - range(1): embedding dimension
 *
 * @param state Google Benchmark state.
 */
static void QueryEngineMetadataFilterBenchmark(benchmark::State& state)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    memoriadb::storage::AppendOnlyInMemoryContentStore content_store;
    memoriadb::storage::AppendOnlyInMemoryEmbeddingStore embedding_store;
    PopulateStores(content_store, embedding_store, num_records, dimension);

    memoriadb::query::QueryEngineImpl query_engine(content_store, embedding_store);
    memoriadb::query::QueryRequest request = MakeBaseRequest(dimension);
    request.filters["project"] = "memoriadb";
    request.filters["type"] = "design";

    for (auto _ : state)
    {
        memoriadb::api::SearchResult result = query_engine.Search(request);
        benchmark::DoNotOptimize(result);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));
}

/**
 * @brief Benchmarks end-to-end query execution with modality filtering.
 *
 * Args:
 * - range(0): number of records
 * - range(1): embedding dimension
 *
 * @param state Google Benchmark state.
 */
static void QueryEngineModalityFilterBenchmark(benchmark::State& state)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    memoriadb::storage::AppendOnlyInMemoryContentStore content_store;
    memoriadb::storage::AppendOnlyInMemoryEmbeddingStore embedding_store;
    PopulateStores(content_store, embedding_store, num_records, dimension);

    memoriadb::query::QueryEngineImpl query_engine(content_store, embedding_store);
    memoriadb::query::QueryRequest request = MakeBaseRequest(dimension);
    request.modality_scope = memoriadb::core::Modality::Text;

    for (auto _ : state)
    {
        memoriadb::api::SearchResult result = query_engine.Search(request);
        benchmark::DoNotOptimize(result);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));
}

/**
 * @brief Benchmarks end-to-end query execution with timestamp filtering.
 *
 * Args:
 * - range(0): number of records
 * - range(1): embedding dimension
 *
 * @param state Google Benchmark state.
 */
static void QueryEngineTimeFilterBenchmark(benchmark::State& state)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    memoriadb::storage::AppendOnlyInMemoryContentStore content_store;
    memoriadb::storage::AppendOnlyInMemoryEmbeddingStore embedding_store;
    PopulateStores(content_store, embedding_store, num_records, dimension);

    memoriadb::query::QueryEngineImpl query_engine(content_store, embedding_store);
    memoriadb::query::QueryRequest request = MakeBaseRequest(dimension);
    request.time_range.start = 1000 + static_cast<memoriadb::core::Timestamp>(num_records / 2);
    request.time_range.end = 1000 + static_cast<memoriadb::core::Timestamp>(num_records - 1);

    for (auto _ : state)
    {
        memoriadb::api::SearchResult result = query_engine.Search(request);
        benchmark::DoNotOptimize(result);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));
}

/**
 * @brief Benchmarks end-to-end query execution with metadata, modality, and time filtering.
 *
 * Args:
 * - range(0): number of records
 * - range(1): embedding dimension
 *
 * @param state Google Benchmark state.
 */
static void QueryEngineHybridFilterBenchmark(benchmark::State& state)
{
    const std::size_t num_records = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    memoriadb::storage::AppendOnlyInMemoryContentStore content_store;
    memoriadb::storage::AppendOnlyInMemoryEmbeddingStore embedding_store;
    PopulateStores(content_store, embedding_store, num_records, dimension);

    memoriadb::query::QueryEngineImpl query_engine(content_store, embedding_store);
    memoriadb::query::QueryRequest request = MakeBaseRequest(dimension);
    request.filters["project"] = "memoriadb";
    request.modality_scope = memoriadb::core::Modality::Text;
    request.time_range.start = 1000 + static_cast<memoriadb::core::Timestamp>(num_records / 4);
    request.time_range.end = 1000 + static_cast<memoriadb::core::Timestamp>(num_records - 1);
    request.ranking_options.prefer_recent = true;

    for (auto _ : state)
    {
        memoriadb::api::SearchResult result = query_engine.Search(request);
        benchmark::DoNotOptimize(result);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_records));
}

BENCHMARK(QueryEnginePureVectorBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(QueryEngineMetadataFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(QueryEngineModalityFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(QueryEngineTimeFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK(QueryEngineHybridFilterBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK_MAIN();