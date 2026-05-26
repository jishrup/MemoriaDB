#include <benchmark/benchmark.h>

#include "core/embedding_record.hpp"

#include "query/vector_block_builder.hpp"
#include "query/vector_scan.hpp"

using namespace memoriadb;

static void VectorScanBenchmark(benchmark::State& state)
{
    const int num_embeddings = state.range(0);
    const int dimension = state.range(1);

    std::vector<core::EmbeddingRecord> embeddings;
    embeddings.reserve(num_embeddings);

    for (int i = 0; i < num_embeddings; i++)
    {
        core::EmbeddingRecord record;
        record.embedding_id = i;
        record.content_id = i;
        record.dimension = dimension;
        record.embedding_space_id = "test";
        record.distance_metric = core::DistanceMetric::Cosine;

        record.vector.resize(dimension, 0.1f);
        embeddings.push_back(record);
    }

    query::QueryRequest request;
    request.embedding_space_id = "test";
    request.dimension = dimension;
    request.distance_metric = core::DistanceMetric::Cosine;
    request.top_k = 10;
    request.query_vector.resize(dimension, 0.1f);

    for (auto _ : state)
    {
        auto result = query::VectorScan::Search(request, embeddings);
        benchmark::DoNotOptimize(result);
    }
}

/**
 * @brief Benchmarks large exact vector scan workload after cache-aware prefetching.
 *
 * @param state Google Benchmark state.
 */
static void VectorScanLargeWorkingSetBenchmark(benchmark::State& state)
{
    const int num_embeddings = state.range(0);
    const int dimension = state.range(1);

    std::vector<core::EmbeddingRecord> embeddings;
    embeddings.reserve(num_embeddings);

    for (int index = 0; index < num_embeddings; index++)
    {
        core::EmbeddingRecord record;
        record.embedding_id = index;
        record.content_id = index;
        record.dimension = dimension;
        record.embedding_space_id = "test";
        record.distance_metric = core::DistanceMetric::Cosine;

        record.vector.resize(dimension);

        for (int vector_index = 0; vector_index < dimension; vector_index++)
        {
            record.vector[vector_index] =
                static_cast<float>(((index + vector_index) % 11) + 1) * 0.05F;
        }

        embeddings.push_back(std::move(record));
    }

    query::QueryRequest request;
    request.embedding_space_id = "test";
    request.dimension = dimension;
    request.distance_metric = core::DistanceMetric::Cosine;
    request.top_k = 10;
    request.query_vector.resize(dimension, 0.1F);

    for (auto _ : state)
    {
        auto result = query::VectorScan::Search(request, embeddings);
        benchmark::DoNotOptimize(result);
    }
}

/**
 * @brief Benchmarks contiguous VectorBlock scan execution.
 *
 * @param state Google Benchmark state.
 */
static void VectorBlockScanBenchmark(benchmark::State& state)
{
    const int num_embeddings = state.range(0);
    const int dimension = state.range(1);

    std::vector<core::EmbeddingRecord> embeddings;
    embeddings.reserve(num_embeddings);

    for (int index = 0; index < num_embeddings; index++)
    {
        core::EmbeddingRecord record;
        record.embedding_id = index;
        record.content_id = index;
        record.dimension = dimension;
        record.embedding_space_id = "test";
        record.distance_metric = core::DistanceMetric::Cosine;

        record.vector.resize(dimension);

        for (int vector_index = 0; vector_index < dimension; vector_index++)
        {
            record.vector[vector_index] = static_cast<float>(((index + vector_index) % 11) + 1) * 0.05F;
        }

        embeddings.push_back(std::move(record));
    }

    const query::VectorBlock block = query::VectorBlockBuilder::Build(embeddings);

    query::QueryRequest request;
    request.embedding_space_id = "test";
    request.dimension = dimension;
    request.distance_metric = core::DistanceMetric::Cosine;
    request.top_k = 10;
    request.query_vector.resize(dimension, 0.1F);

    for (auto _ : state)
    {
        auto result = query::VectorScan::SearchBlock(request, block);

        benchmark::DoNotOptimize(result);
    }
}

BENCHMARK(VectorScanBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512})
    ->Args({50000, 512});

BENCHMARK(VectorScanLargeWorkingSetBenchmark)
    ->Args({100000, 512});

BENCHMARK(VectorBlockScanBenchmark)
    ->Args({10000, 512})
    ->Args({50000, 512})
    ->Args({100000, 512});

BENCHMARK_MAIN();