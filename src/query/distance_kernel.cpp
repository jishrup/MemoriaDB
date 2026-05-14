#include "query/distance_kernel.hpp"

#include <cmath>
#include <limits>

namespace memoriadb
{
namespace query
{

/**
 * @brief Computes scalar cosine similarity between two vectors.
 *
 * The query path validates vector dimension compatibility before scan
 * execution, so this scalar kernel assumes both vectors have equal size.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Cosine similarity score.
 */
float DistanceKernel::ComputeCosineSimilarityScalar(const std::vector<float>& left,
                                                    const std::vector<float>& right)
{
    float dot_product = 0.0F;
    float left_norm = 0.0F;
    float right_norm = 0.0F;

    for (std::size_t index = 0; index < left.size(); index++)
    {
        dot_product += left[index] * right[index];
        left_norm += left[index] * left[index];
        right_norm += right[index] * right[index];
    }

    if (left_norm == 0.0F || right_norm == 0.0F)
    {
        return -std::numeric_limits<float>::infinity();
    }

    return dot_product / (std::sqrt(left_norm) * std::sqrt(right_norm));
}

/**
 * @brief Computes scalar dot product between two vectors.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Dot product score.
 */
float DistanceKernel::ComputeDotProductScalar(const std::vector<float>& left,
                                              const std::vector<float>& right)
{
    float dot_product = 0.0F;

    for (std::size_t index = 0; index < left.size(); index++)
    {
        dot_product += left[index] * right[index];
    }

    return dot_product;
}

/**
 * @brief Computes scalar negative squared L2 distance between two vectors.
 *
 * Negative distance is returned so the existing ranking contract remains
 * unchanged: larger score means better match.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Negative squared L2 distance score.
 */
float DistanceKernel::ComputeNegativeL2DistanceScalar(const std::vector<float>& left,
                                                      const std::vector<float>& right)
{
    float squared_distance = 0.0F;

    for (std::size_t index = 0; index < left.size(); index++)
    {
        const float difference = left[index] - right[index];
        squared_distance += difference * difference;
    }

    return -squared_distance;
}

}  // namespace query
}  // namespace memoriadb