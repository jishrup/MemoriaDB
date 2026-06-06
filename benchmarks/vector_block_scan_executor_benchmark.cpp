#include <benchmark/benchmark.h>

#include <vector>

#include "core/embedding_record.hpp"
#include "query/query_request.hpp"
#include "query/vector_block_builder.hpp"
#include "query/vector_block_scan_executor.hpp"
#include "query/vector_scan.hpp"
#include "query/vector_scan_planner.hpp"

namespace
{

/**
 * @brief Builds deterministic embedding records for benchmark use.
 *
 * @param num_embeddings Number of embeddings.
 * @param dimension Vector dimension.
 * @return std::vector<memoriadb::core::EmbeddingRecord> Embedding records.
 */
std::vector<memoriadb::core::EmbeddingRecord> BuildEmbeddingRecords(std::size_t num_embeddings,
                                                                    std::size_t dimension)
{
    std::vector<memoriadb::core::EmbeddingRecord> embeddings;
    embeddings.reserve(num_embeddings);

    for (std::size_t index = 0; index < num_embeddings; index++)
    {
        memoriadb::core::EmbeddingRecord record;
        record.embedding_id = static_cast<memoriadb::core::EmbeddingId>(index + 1);
        record.content_id = static_cast<memoriadb::core::ContentId>(index + 1);
        record.embedding_space_id = "benchmark_space";
        record.embedding_model = "benchmark_model";
        record.dimension = static_cast<std::uint32_t>(dimension);
        record.distance_metric = memoriadb::core::DistanceMetric::Cosine;
        record.modality_projection = "text";
        record.source_field = "raw_text";
        record.created_at = static_cast<memoriadb::core::Timestamp>(1000 + index);
        record.vector.resize(dimension);

        for (std::size_t vector_index = 0; vector_index < dimension; vector_index++)
        {
            record.vector[vector_index] = static_cast<float>(((index + vector_index) % 11) + 1) * 0.05F;
        }

        embeddings.push_back(std::move(record));
    }

    return embeddings;
}

/**
 * @brief Builds a benchmark query request.
 *
 * @param dimension Vector dimension.
 * @return memoriadb::query::QueryRequest Query request.
 */
memoriadb::query::QueryRequest BuildQueryRequest(std::size_t dimension)
{
    memoriadb::query::QueryRequest request;
    request.embedding_space_id = "benchmark_space";
    request.dimension = static_cast<std::uint32_t>(dimension);
    request.distance_metric = memoriadb::core::DistanceMetric::Cosine;
    request.top_k = 10;
    request.query_vector.resize(dimension, 0.1F);

    return request;
}

}  // namespace

/**
 * @brief Benchmarks direct VectorBlock scan execution.
 *
 * @param state Google Benchmark state.
 */
static void VectorBlockExecutorDirectBenchmark(benchmark::State& state)
{
    const std::size_t num_embeddings = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    const std::vector<memoriadb::core::EmbeddingRecord> embeddings = BuildEmbeddingRecords(num_embeddings, dimension);

    const memoriadb::query::VectorBlock block = memoriadb::query::VectorBlockBuilder::Build(embeddings);

    const memoriadb::query::QueryRequest request = BuildQueryRequest(dimension);

    memoriadb::query::VectorScanPlan plan;
    plan.strategy = memoriadb::query::VectorScanStrategy::VectorBlockScan;
    plan.worker_count = 1;

    for (auto _ : state)
    {
        memoriadb::query::VectorScanResponse response = memoriadb::query::VectorBlockScanExecutor::Execute(request, block, plan);

        benchmark::DoNotOptimize(response.results.data());
        benchmark::DoNotOptimize(response.results.size());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_embeddings));
}

/**
 * @brief Benchmarks partitioned sequential VectorBlock scan execution.
 *
 * @param state Google Benchmark state.
 */
static void VectorBlockExecutorPartitionedSequentialBenchmark(benchmark::State& state)
{
    const std::size_t num_embeddings = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));
    const std::size_t worker_count = static_cast<std::size_t>(state.range(2));

    const std::vector<memoriadb::core::EmbeddingRecord> embeddings = BuildEmbeddingRecords(num_embeddings, dimension);

    const memoriadb::query::VectorBlock block = memoriadb::query::VectorBlockBuilder::Build(embeddings);

    const memoriadb::query::QueryRequest request = BuildQueryRequest(dimension);

    memoriadb::query::VectorScanPlan plan;
    plan.strategy = memoriadb::query::VectorScanStrategy::ParallelVectorBlockScan;
    plan.worker_count = worker_count;

    for (auto _ : state)
    {
        memoriadb::query::VectorScanResponse response = memoriadb::query::VectorBlockScanExecutor::Execute(request, block, plan);

        benchmark::DoNotOptimize(response.results.data());
        benchmark::DoNotOptimize(response.results.size());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_embeddings));
}

BENCHMARK(VectorBlockExecutorDirectBenchmark)
    ->Args({10000, 512})
    ->Args({50000, 512})
    ->Args({100000, 512});

BENCHMARK(VectorBlockExecutorPartitionedSequentialBenchmark)
    ->Args({10000, 512, 2})
    ->Args({50000, 512, 2})
    ->Args({100000, 512, 2})
    ->Args({100000, 512, 4});

BENCHMARK_MAIN();