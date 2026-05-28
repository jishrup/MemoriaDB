#include <benchmark/benchmark.h>

#include <vector>

#include "query/distance_kernel.hpp"

namespace
{

/**
 * @brief Builds a deterministic vector for distance kernel benchmarks.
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

}  // namespace

/**
 * @brief Benchmarks scalar cosine similarity kernel.
 *
 * @param state Google Benchmark state.
 */
static void DistanceKernelCosineScalarBenchmark(benchmark::State& state)
{
    const std::size_t dimension = static_cast<std::size_t>(state.range(0));

    const std::vector<float> left = MakeVector(dimension, 0);
    const std::vector<float> right = MakeVector(dimension, 3);

    for (auto _ : state)
    {
        float score = memoriadb::query::DistanceKernel::ComputeCosineSimilarityScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));
        benchmark::DoNotOptimize(score);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(dimension));
}

/**
 * @brief Benchmarks scalar dot product kernel.
 *
 * @param state Google Benchmark state.
 */
static void DistanceKernelDotProductScalarBenchmark(benchmark::State& state)
{
    const std::size_t dimension = static_cast<std::size_t>(state.range(0));

    const std::vector<float> left = MakeVector(dimension, 0);
    const std::vector<float> right = MakeVector(dimension, 3);

    for (auto _ : state)
    {
        float score = memoriadb::query::DistanceKernel::ComputeDotProductScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));
        benchmark::DoNotOptimize(score);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(dimension));
}

/**
 * @brief Benchmarks scalar negative squared L2 distance kernel.
 *
 * @param state Google Benchmark state.
 */
static void DistanceKernelNegativeL2ScalarBenchmark(benchmark::State& state)
{
    const std::size_t dimension = static_cast<std::size_t>(state.range(0));

    const std::vector<float> left = MakeVector(dimension, 0);
    const std::vector<float> right = MakeVector(dimension, 3);

    for (auto _ : state)
    {
        float score = memoriadb::query::DistanceKernel::ComputeNegativeL2DistanceScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));
        benchmark::DoNotOptimize(score);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(dimension));
}

/**
 * @brief Benchmarks dispatched cosine similarity kernel.
 *
 * @param state Google Benchmark state.
 */
static void DistanceKernelCosineDispatchBenchmark(benchmark::State& state)
{
    const std::size_t dimension = static_cast<std::size_t>(state.range(0));

    const std::vector<float> left = MakeVector(dimension, 0);
    const std::vector<float> right = MakeVector(dimension, 3);

    for (auto _ : state)
    {
        float score =
            memoriadb::query::DistanceKernel::ComputeCosineSimilarity(left, right);

        benchmark::DoNotOptimize(score);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(dimension));
}

BENCHMARK(DistanceKernelCosineScalarBenchmark)
    ->Arg(128)
    ->Arg(512)
    ->Arg(1024)
    ->Arg(1536);

BENCHMARK(DistanceKernelCosineDispatchBenchmark)
    ->Arg(128)
    ->Arg(512)
    ->Arg(1024)
    ->Arg(1536);

BENCHMARK(DistanceKernelDotProductScalarBenchmark)
    ->Arg(128)
    ->Arg(512)
    ->Arg(1024)
    ->Arg(1536);

BENCHMARK(DistanceKernelNegativeL2ScalarBenchmark)
    ->Arg(128)
    ->Arg(512)
    ->Arg(1024)
    ->Arg(1536);

BENCHMARK_MAIN();