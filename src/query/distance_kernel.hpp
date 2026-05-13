#pragma once

#include <vector>

namespace memoriadb
{
namespace query
{

/**
 * @brief Provides scalar distance and similarity kernels for vector search.
 *
 * This separates low-level vector math from VectorScan so Phase 2 SIMD kernels
 * can be added without changing query execution, filtering, ranking, or result
 * construction logic.
 */
class DistanceKernel
{
public:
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
     * @brief Computes scalar dot product between two vectors.
     *
     * @param left Left vector.
     * @param right Right vector.
     * @return float Dot product score.
     */
    static float ComputeDotProductScalar(const std::vector<float>& left,
                                         const std::vector<float>& right);

    /**
     * @brief Computes scalar negative squared L2 distance between two vectors.
     *
     * @param left Left vector.
     * @param right Right vector.
     * @return float Negative squared L2 distance score.
     */
    static float ComputeNegativeL2DistanceScalar(const std::vector<float>& left,
                                                 const std::vector<float>& right);
};

}  // namespace query
}  // namespace memoriadb