#include <benchmark/benchmark.h>

#include "query/vector_scan.hpp"
#include "core/embedding_record.hpp"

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

BENCHMARK(VectorScanBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512})
    ->Args({50000, 512});

BENCHMARK_MAIN();