#pragma once

#include <cstdint>
#include <vector>

#include "config/system_config.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Provides distance and similarity kernels for vector search.
 *
 * DistanceKernel separates low-level vector math from VectorScan so Phase 2
 * SIMD kernels can be added without changing query execution, filtering,
 * ranking, or result construction logic.
 */
class DistanceKernel
{
public:
    /**
     * @brief Computes cosine similarity using detected system configuration.
     *
     * This method uses DetectSystemConfig() internally and dispatches to the
     * best available cosine implementation for the current build target.
     *
     * @param left Left vector.
     * @param right Right vector.
     * @return float Cosine similarity score.
     */
    static float ComputeCosineSimilarity(const std::vector<float>& left,
                                         const std::vector<float>& right);

    /**
     * @brief Computes cosine similarity using explicit system configuration.
     *
     * This overload is useful for tests, benchmarks, and future runtime
     * configuration where callers may want to force scalar or SIMD execution.
     *
     * @param left Left vector.
     * @param right Right vector.
     * @param system_config System-level execution configuration.
     * @return float Cosine similarity score.
     */
    static float ComputeCosineSimilarity(const std::vector<float>& left,
                                         const std::vector<float>& right,
                                         const config::SystemConfig& system_config);

    /**
     * @brief Computes cosine similarity using raw vector pointers and detected system configuration.
     *
     * This overload is used by contiguous vector block scan execution to avoid
     * temporary vector allocation and row-copy overhead.
     *
     * @param left Left vector pointer.
     * @param right Right vector pointer.
     * @param dimension Vector dimension.
     * @return float Cosine similarity score.
     */
    static float ComputeCosineSimilarity(const float* left,
                                         const float* right,
                                         std::uint32_t dimension);

    /**
     * @brief Computes cosine similarity using raw vector pointers and explicit system configuration.
     *
     * This method dispatches cosine similarity computation through scalar or SIMD
     * execution depending on the configured SIMD mode and current build support.
     *
     * Unsupported SIMD modes automatically fall back to the scalar implementation.
     *
     * @param left Left vector pointer.
     * @param right Right vector pointer.
     * @param dimension Vector dimension.
     * @param system_config System-level execution configuration.
     * @return float Cosine similarity score.
     */
    static float ComputeCosineSimilarity(const float* left,
                                         const float* right,
                                         std::uint32_t dimension,
                                         const config::SystemConfig& system_config);

    /**
     * @brief Computes scalar cosine similarity between two vectors.
     *
     * @param left Left vector.
     * @param right Right vector.
     * @return float Cosine similarity score.
     */
    static float ComputeCosineSimilarityScalar(const std::vector<float>& left,
                                               const std::vector<float>& right);

    /**
     * @brief Computes scalar cosine similarity using raw vector pointers.
     *
     * @param left Left vector pointer.
     * @param right Right vector pointer.
     * @param dimension Vector dimension.
     * @return float Cosine similarity score.
     */
    static float ComputeCosineSimilarityScalar(const float* left,
                                               const float* right,
                                               std::uint32_t dimension);

    /**
     * @brief Computes scalar dot product between two vectors.
     *
     * @param left Left vector.
     * @param right Right vector.
     * @return float Dot product score.
     */
    static float ComputeDotProductScalar(const std::vector<float>& left,
                                         const std::vector<float>& right);

    /**
     * @brief Computes scalar dot product using raw vector pointers.
     *
     * @param left Left vector pointer.
     * @param right Right vector pointer.
     * @param dimension Vector dimension.
     * @return float Dot product score.
     */
    static float ComputeDotProductScalar(const float* left,
                                         const float* right,
                                         std::uint32_t dimension);

    /**
     * @brief Computes scalar negative squared L2 distance between two vectors.
     *
     * @param left Left vector.
     * @param right Right vector.
     * @return float Negative squared L2 distance score.
     */
    static float ComputeNegativeL2DistanceScalar(const std::vector<float>& left,
                                                 const std::vector<float>& right);

    /**
     * @brief Computes scalar negative squared L2 distance using raw vector pointers.
     *
     * @param left Left vector pointer.
     * @param right Right vector pointer.
     * @param dimension Vector dimension.
     * @return float Negative squared L2 distance score.
     */
    static float ComputeNegativeL2DistanceScalar(const float* left,
                                                 const float* right,
                                                 std::uint32_t dimension);
};

}  // namespace query
}  // namespace memoriadb