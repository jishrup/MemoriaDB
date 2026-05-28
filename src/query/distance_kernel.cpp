#include "query/distance_kernel.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#endif

namespace memoriadb
{
namespace query
{
namespace
{

#if defined(__ARM_NEON) || defined(__ARM_NEON__)

/**
 * @brief Horizontally sums all lanes of a 128-bit NEON float vector.
 *
 * @param value NEON vector containing four float lanes.
 * @return float Sum of all lanes.
 */
float HorizontalAddFloat32x4(float32x4_t value)
{
#if defined(__aarch64__)
    return vaddvq_f32(value);
#else
    const float32x2_t pair_sum = vadd_f32(vget_low_f32(value), vget_high_f32(value));
    const float32x2_t final_sum = vpadd_f32(pair_sum, pair_sum);

    return vget_lane_f32(final_sum, 0);
#endif
}

/**
 * @brief Computes cosine similarity using ARM NEON and raw vector pointers.
 *
 * This implementation processes four float elements per loop iteration and
 * finishes any remaining tail elements with scalar code.
 *
 * @param left Left vector pointer.
 * @param right Right vector pointer.
 * @param dimension Vector dimension.
 * @return float Cosine similarity score.
 */
float ComputeCosineSimilarityNeon(const float* left,
                                  const float* right,
                                  std::uint32_t dimension)
{
    float32x4_t dot_product_vector = vdupq_n_f32(0.0F);
    float32x4_t left_norm_vector = vdupq_n_f32(0.0F);
    float32x4_t right_norm_vector = vdupq_n_f32(0.0F);

    std::uint32_t index = 0;

    for (; index + 4 <= dimension; index += 4)
    {
        const float32x4_t left_values = vld1q_f32(left + index);
        const float32x4_t right_values = vld1q_f32(right + index);

        dot_product_vector = vmlaq_f32(dot_product_vector, left_values, right_values);
        left_norm_vector = vmlaq_f32(left_norm_vector, left_values, left_values);
        right_norm_vector = vmlaq_f32(right_norm_vector, right_values, right_values);
    }

    float dot_product = HorizontalAddFloat32x4(dot_product_vector);
    float left_norm = HorizontalAddFloat32x4(left_norm_vector);
    float right_norm = HorizontalAddFloat32x4(right_norm_vector);

    for (; index < dimension; index++)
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

#endif

}  // namespace

/**
 * @brief Computes cosine similarity using detected system configuration.
 *
 * This method caches the detected system configuration and dispatches cosine
 * similarity computation through the appropriate execution path.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Cosine similarity score.
 */
float DistanceKernel::ComputeCosineSimilarity(const std::vector<float>& left,
                                              const std::vector<float>& right)
{
    static const config::SystemConfig detected_config = config::DetectSystemConfig();

    return ComputeCosineSimilarity(left, right, detected_config);
}

/**
 * @brief Computes cosine similarity using explicit system configuration.
 *
 * This method dispatches cosine similarity computation through scalar or SIMD
 * execution depending on the configured SIMD mode and current build support.
 *
 * Unsupported SIMD modes automatically fall back to the scalar implementation.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @param system_config System-level execution configuration.
 * @return float Cosine similarity score.
 */
float DistanceKernel::ComputeCosineSimilarity(const std::vector<float>& left,
                                              const std::vector<float>& right,
                                              const config::SystemConfig& system_config)
{
    return ComputeCosineSimilarity(left.data(),
                                   right.data(),
                                   static_cast<std::uint32_t>(left.size()),
                                   system_config);
}

/**
 * @brief Computes cosine similarity using raw vector pointers and detected system configuration.
 *
 * @param left Left vector pointer.
 * @param right Right vector pointer.
 * @param dimension Vector dimension.
 * @return float Cosine similarity score.
 */
float DistanceKernel::ComputeCosineSimilarity(const float* left,
                                              const float* right,
                                              std::uint32_t dimension)
{
    static const config::SystemConfig detected_config = config::DetectSystemConfig();

    return ComputeCosineSimilarity(left, right, dimension, detected_config);
}

/**
 * @brief Computes cosine similarity using raw vector pointers and explicit system configuration.
 *
 * Unsupported SIMD modes automatically fall back to scalar execution.
 *
 * @param left Left vector pointer.
 * @param right Right vector pointer.
 * @param dimension Vector dimension.
 * @param system_config System-level execution configuration.
 * @return float Cosine similarity score.
 */
float DistanceKernel::ComputeCosineSimilarity(const float* left,
                                              const float* right,
                                              std::uint32_t dimension,
                                              const config::SystemConfig& system_config)
{
    switch (system_config.simd_mode)
    {
        case config::SimdMode::ScalarOnly:
        {
            return ComputeCosineSimilarityScalar(left, right, dimension);
        }

        case config::SimdMode::Neon:
        {
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
            return ComputeCosineSimilarityNeon(left, right, dimension);
#else
            return ComputeCosineSimilarityScalar(left, right, dimension);
#endif
        }

        case config::SimdMode::Avx2:
        {
            return ComputeCosineSimilarityScalar(left, right, dimension);
        }

        case config::SimdMode::Avx512:
        {
            return ComputeCosineSimilarityScalar(left, right, dimension);
        }

        case config::SimdMode::Auto:
        {
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
            return ComputeCosineSimilarityNeon(left, right, dimension);
#else
            return ComputeCosineSimilarityScalar(left, right, dimension);
#endif
        }
    }

    return ComputeCosineSimilarityScalar(left, right, dimension);
}

/**
 * @brief Computes scalar cosine similarity between two vectors.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Cosine similarity score.
 */
float DistanceKernel::ComputeCosineSimilarityScalar(const std::vector<float>& left,
                                                    const std::vector<float>& right)
{
    return ComputeCosineSimilarityScalar(left.data(),
                                         right.data(),
                                         static_cast<std::uint32_t>(left.size()));
}

/**
 * @brief Computes scalar cosine similarity using raw vector pointers.
 *
 * @param left Left vector pointer.
 * @param right Right vector pointer.
 * @param dimension Vector dimension.
 * @return float Cosine similarity score.
 */
float DistanceKernel::ComputeCosineSimilarityScalar(const float* left,
                                                    const float* right,
                                                    std::uint32_t dimension)
{
    float dot_product = 0.0F;
    float left_norm = 0.0F;
    float right_norm = 0.0F;

    for (std::uint32_t index = 0; index < dimension; index++)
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
    return ComputeDotProductScalar(left.data(),
                                   right.data(),
                                   static_cast<std::uint32_t>(left.size()));
}

/**
 * @brief Computes scalar dot product using raw vector pointers.
 *
 * @param left Left vector pointer.
 * @param right Right vector pointer.
 * @param dimension Vector dimension.
 * @return float Dot product score.
 */
float DistanceKernel::ComputeDotProductScalar(const float* left,
                                              const float* right,
                                              std::uint32_t dimension)
{
    float result = 0.0F;

    for (std::uint32_t index = 0; index < dimension; index++)
    {
        result += left[index] * right[index];
    }

    return result;
}

/**
 * @brief Computes scalar negative squared L2 distance between two vectors.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Negative squared L2 distance score.
 */
float DistanceKernel::ComputeNegativeL2DistanceScalar(const std::vector<float>& left,
                                                      const std::vector<float>& right)
{
    return ComputeNegativeL2DistanceScalar(left.data(),
                                           right.data(),
                                           static_cast<std::uint32_t>(left.size()));
}

/**
 * @brief Computes scalar negative squared L2 distance using raw vector pointers.
 *
 * @param left Left vector pointer.
 * @param right Right vector pointer.
 * @param dimension Vector dimension.
 * @return float Negative squared L2 distance score.
 */
float DistanceKernel::ComputeNegativeL2DistanceScalar(const float* left,
                                                      const float* right,
                                                      std::uint32_t dimension)
{
    float result = 0.0F;

    for (std::uint32_t index = 0; index < dimension; index++)
    {
        const float difference = left[index] - right[index];

        result += difference * difference;
    }

    return -result;
}

}  // namespace query
}  // namespace memoriadb