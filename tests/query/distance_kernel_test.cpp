#include <cmath>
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

    const float score = query::DistanceKernel::ComputeCosineSimilarityScalar(left, right);

    EXPECT_NEAR(score, 1.0F, 0.00001F);
}

/**
 * @brief Verifies cosine similarity for orthogonal vectors.
 */
TEST(DistanceKernelTest, CosineSimilarityReturnsZeroForOrthogonalVectors)
{
    const std::vector<float> left = {1.0F, 0.0F, 0.0F};
    const std::vector<float> right = {0.0F, 1.0F, 0.0F};

    const float score = query::DistanceKernel::ComputeCosineSimilarityScalar(left, right);

    EXPECT_NEAR(score, 0.0F, 0.00001F);
}

/**
 * @brief Verifies cosine similarity behavior when one vector has zero norm.
 */
TEST(DistanceKernelTest, CosineSimilarityReturnsNegativeInfinityForZeroVector)
{
    const std::vector<float> left = {0.0F, 0.0F, 0.0F};
    const std::vector<float> right = {1.0F, 2.0F, 3.0F};

    const float score = query::DistanceKernel::ComputeCosineSimilarityScalar(left, right);

    EXPECT_EQ(score, -std::numeric_limits<float>::infinity());
}

/**
 * @brief Verifies scalar dot product computation.
 */
TEST(DistanceKernelTest, DotProductComputesExpectedScore)
{
    const std::vector<float> left = {1.0F, 2.0F, 3.0F};
    const std::vector<float> right = {4.0F, 5.0F, 6.0F};

    const float score = query::DistanceKernel::ComputeDotProductScalar(left, right);

    EXPECT_NEAR(score, 32.0F, 0.00001F);
}

/**
 * @brief Verifies scalar negative squared L2 distance computation.
 */
TEST(DistanceKernelTest, NegativeL2DistanceComputesExpectedScore)
{
    const std::vector<float> left = {1.0F, 2.0F, 3.0F};
    const std::vector<float> right = {2.0F, 4.0F, 6.0F};

    const float score = query::DistanceKernel::ComputeNegativeL2DistanceScalar(left, right);

    EXPECT_NEAR(score, -14.0F, 0.00001F);
}