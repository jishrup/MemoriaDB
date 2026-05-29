#include <benchmark/benchmark.h>

#include <vector>

#include "core/embedding_record.hpp"
#include "query/vector_block_builder.hpp"

namespace
{

/**
 * @brief Builds a deterministic embedding vector for benchmark use.
 *
 * @param dimension Vector dimension.
 * @param seed Seed used to vary vector values.
 * @return std::vector<float> Embedding vector.
 */
std::vector<float> MakeEmbeddingVector(std::size_t dimension,
                                       std::size_t seed)
{
    std::vector<float> embedding_vector(dimension, 0.0F);

    for (std::size_t index = 0; index < dimension; index++)
    {
        embedding_vector[index] = static_cast<float>(((index + seed) % 11) + 1) * 0.05F;
    }

    return embedding_vector;
}

/**
 * @brief Builds benchmark embedding records.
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
        record.embedding_space_id = "test_space";
        record.embedding_model = "test_model";
        record.dimension = static_cast<std::uint32_t>(dimension);
        record.distance_metric = memoriadb::core::DistanceMetric::Cosine;
        record.modality_projection = "text";
        record.source_field = "raw_text";
        record.vector = MakeEmbeddingVector(dimension, index);
        record.created_at = static_cast<memoriadb::core::Timestamp>(1000 + index);

        embeddings.push_back(std::move(record));
    }

    return embeddings;
}

}  // namespace

/**
 * @brief Benchmarks building contiguous VectorBlock layout from embedding records.
 *
 * @param state Google Benchmark state.
 */
static void VectorBlockBuilderBenchmark(benchmark::State& state)
{
    const std::size_t num_embeddings = static_cast<std::size_t>(state.range(0));
    const std::size_t dimension = static_cast<std::size_t>(state.range(1));

    const std::vector<memoriadb::core::EmbeddingRecord> embeddings = BuildEmbeddingRecords(num_embeddings, dimension);

    for (auto _ : state)
    {
        memoriadb::query::VectorBlock block = memoriadb::query::VectorBlockBuilder::Build(embeddings);

        benchmark::DoNotOptimize(block.vector_data.data());
        benchmark::DoNotOptimize(block.vector_data.size());
        benchmark::DoNotOptimize(block.embedding_ids.data());
        benchmark::DoNotOptimize(block.content_ids.data());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(num_embeddings));
}

BENCHMARK(VectorBlockBuilderBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512})
    ->Args({50000, 512})
    ->Args({100000, 512});

BENCHMARK_MAIN();