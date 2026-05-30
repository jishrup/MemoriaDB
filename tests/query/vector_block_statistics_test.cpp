#include <gtest/gtest.h>

#include "query/vector_block.hpp"
#include "query/vector_block_statistics.hpp"

using namespace memoriadb;

/**
 * @brief Verifies VectorBlock statistics are computed for a populated block.
 */
TEST(VectorBlockStatisticsTest, BuildComputesStatisticsForPopulatedBlock)
{
    query::VectorBlock block;
    block.dimension = 3;
    block.vector_count = 2;
    block.embedding_ids = {1, 2};
    block.content_ids = {10, 20};
    block.vector_data = {1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 6.0F};

    const query::VectorBlockStatistics statistics = query::VectorBlockStatisticsBuilder::Build(block);

    EXPECT_EQ(statistics.vector_count, 2);
    EXPECT_EQ(statistics.dimension, 3);
    EXPECT_EQ(statistics.total_vector_bytes, 6 * sizeof(float));
    EXPECT_EQ(statistics.bytes_per_vector, 3 * sizeof(float));
}

/**
 * @brief Verifies VectorBlock statistics handle an empty block.
 */
TEST(VectorBlockStatisticsTest, BuildComputesStatisticsForEmptyBlock)
{
    const query::VectorBlock block;

    const query::VectorBlockStatistics statistics = query::VectorBlockStatisticsBuilder::Build(block);

    EXPECT_EQ(statistics.vector_count, 0);
    EXPECT_EQ(statistics.dimension, 0);
    EXPECT_EQ(statistics.total_vector_bytes, 0);
    EXPECT_EQ(statistics.bytes_per_vector, 0);
}