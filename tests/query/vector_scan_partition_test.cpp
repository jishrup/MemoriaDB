#include <gtest/gtest.h>

#include "query/vector_scan_partition.hpp"

using namespace memoriadb;

/**
 * @brief Verifies partition builder returns no partitions for empty input.
 */
TEST(VectorScanPartitionTest, BuildReturnsEmptyForZeroVectors)
{
    const std::vector<query::VectorScanPartition> partitions = query::VectorScanPartitionBuilder::Build(0, 4);

    EXPECT_TRUE(partitions.empty());
}

/**
 * @brief Verifies partition builder returns no partitions for zero workers.
 */
TEST(VectorScanPartitionTest, BuildReturnsEmptyForZeroWorkers)
{
    const std::vector<query::VectorScanPartition> partitions = query::VectorScanPartitionBuilder::Build(100, 0);

    EXPECT_TRUE(partitions.empty());
}

/**
 * @brief Verifies partition builder creates balanced contiguous partitions.
 */
TEST(VectorScanPartitionTest, BuildCreatesBalancedContiguousPartitions)
{
    const std::vector<query::VectorScanPartition> partitions = query::VectorScanPartitionBuilder::Build(10, 3);

    ASSERT_EQ(partitions.size(), 3);

    EXPECT_EQ(partitions[0].start_index, 0);
    EXPECT_EQ(partitions[0].end_index, 4);

    EXPECT_EQ(partitions[1].start_index, 4);
    EXPECT_EQ(partitions[1].end_index, 7);

    EXPECT_EQ(partitions[2].start_index, 7);
    EXPECT_EQ(partitions[2].end_index, 10);
}

/**
 * @brief Verifies worker count is capped by vector count.
 */
TEST(VectorScanPartitionTest, BuildCapsPartitionsByVectorCount)
{
    const std::vector<query::VectorScanPartition> partitions = query::VectorScanPartitionBuilder::Build(3, 8);

    ASSERT_EQ(partitions.size(), 3);

    EXPECT_EQ(partitions[0].start_index, 0);
    EXPECT_EQ(partitions[0].end_index, 1);

    EXPECT_EQ(partitions[1].start_index, 1);
    EXPECT_EQ(partitions[1].end_index, 2);

    EXPECT_EQ(partitions[2].start_index, 2);
    EXPECT_EQ(partitions[2].end_index, 3);
}