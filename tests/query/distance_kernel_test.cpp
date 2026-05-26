#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "query/distance_kernel.hpp"

using namespace memoriadb;

/**
 * @brief Verifies cosine similarity for identical vectors.
 */
TEST(DistanceKernelTest, CosineSimilarityReturnsOneForIdenticalVectors)
{
    const std::vector<float> left = {1.0F, 2.0F, 3.0F};
    const std::vector<float> right = {1.0F, 2.0F, 3.0F};

    const float score = query::DistanceKernel::ComputeCosineSimilarityScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    EXPECT_NEAR(score, 1.0F, 0.00001F);
}

/**
 * @brief Verifies cosine similarity for orthogonal vectors.
 */
TEST(DistanceKernelTest, CosineSimilarityReturnsZeroForOrthogonalVectors)
{
    const std::vector<float> left = {1.0F, 0.0F, 0.0F};
    const std::vector<float> right = {0.0F, 1.0F, 0.0F};

    const float score = query::DistanceKernel::ComputeCosineSimilarityScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    EXPECT_NEAR(score, 0.0F, 0.00001F);
}

/**
 * @brief Verifies cosine similarity behavior when one vector has zero norm.
 */
TEST(DistanceKernelTest, CosineSimilarityReturnsNegativeInfinityForZeroVector)
{
    const std::vector<float> left = {0.0F, 0.0F, 0.0F};
    const std::vector<float> right = {1.0F, 2.0F, 3.0F};

    const float score = query::DistanceKernel::ComputeCosineSimilarityScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    EXPECT_EQ(score, -std::numeric_limits<float>::infinity());
}

/**
 * @brief Verifies scalar dot product computation.
 */
TEST(DistanceKernelTest, DotProductComputesExpectedScore)
{
    const std::vector<float> left = {1.0F, 2.0F, 3.0F};
    const std::vector<float> right = {4.0F, 5.0F, 6.0F};

    const float score = query::DistanceKernel::ComputeDotProductScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    EXPECT_NEAR(score, 32.0F, 0.00001F);
}

/**
 * @brief Verifies scalar negative squared L2 distance computation.
 */
TEST(DistanceKernelTest, NegativeL2DistanceComputesExpectedScore)
{
    const std::vector<float> left = {1.0F, 2.0F, 3.0F};
    const std::vector<float> right = {2.0F, 4.0F, 6.0F};

    const float score = query::DistanceKernel::ComputeNegativeL2DistanceScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    EXPECT_NEAR(score, -14.0F, 0.00001F);
}

/**
 * @brief Verifies dispatched cosine similarity matches scalar cosine similarity.
 */
TEST(DistanceKernelTest, CosineSimilarityDispatchMatchesScalarImplementation)
{
    const std::vector<float> left =
    {
        0.10F, 0.20F, 0.30F, 0.40F,
        0.50F, 0.60F, 0.70F, 0.80F,
        0.90F, 1.00F, 1.10F
    };

    const std::vector<float> right =
    {
        1.10F, 1.00F, 0.90F, 0.80F,
        0.70F, 0.60F, 0.50F, 0.40F,
        0.30F, 0.20F, 0.10F
    };

    const float scalar_score = query::DistanceKernel::ComputeCosineSimilarityScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    const float dispatched_score = query::DistanceKernel::ComputeCosineSimilarity(left, right);

    EXPECT_NEAR(dispatched_score, scalar_score, 0.00001F);
}

/**
 * @brief Verifies explicit scalar-only config uses scalar-compatible cosine output.
 */
TEST(DistanceKernelTest, CosineSimilaritySupportsScalarOnlySystemConfig)
{
    const std::vector<float> left =
    {
        0.10F, 0.20F, 0.30F, 0.40F,
        0.50F, 0.60F, 0.70F
    };

    const std::vector<float> right =
    {
        0.70F, 0.60F, 0.50F, 0.40F,
        0.30F, 0.20F, 0.10F
    };

    config::SystemConfig system_config;
    system_config.simd_mode = config::SimdMode::ScalarOnly;

    const float scalar_score = query::DistanceKernel::ComputeCosineSimilarityScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    const float configured_score = query::DistanceKernel::ComputeCosineSimilarity(left,
                                                                                  right,
                                                                                  system_config);

    EXPECT_NEAR(configured_score, scalar_score, 0.00001F);
}

/**
 * @brief Verifies explicit auto config produces scalar-compatible cosine output.
 */
TEST(DistanceKernelTest, CosineSimilaritySupportsAutoSystemConfig)
{
    const std::vector<float> left =
    {
        1.0F, 2.0F, 3.0F, 4.0F,
        5.0F, 6.0F, 7.0F, 8.0F,
        9.0F
    };

    const std::vector<float> right =
    {
        9.0F, 8.0F, 7.0F, 6.0F,
        5.0F, 4.0F, 3.0F, 2.0F,
        1.0F
    };

    config::SystemConfig system_config;
    system_config.simd_mode = config::SimdMode::Auto;

    const float scalar_score = query::DistanceKernel::ComputeCosineSimilarityScalar(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));

    const float configured_score = query::DistanceKernel::ComputeCosineSimilarity(left,
                                                                                  right,
                                                                                  system_config);

    EXPECT_NEAR(configured_score, scalar_score, 0.00001F);
}