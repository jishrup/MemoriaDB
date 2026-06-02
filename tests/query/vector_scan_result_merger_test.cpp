#include <gtest/gtest.h>

#include "query/vector_scan_result_merger.hpp"

using namespace memoriadb;

/**
 * @brief Verifies merger returns globally sorted top-k results.
 */
TEST(VectorScanResultMergerTest, MergeReturnsGlobalTopKResults)
{
    query::VectorScanResponse first_partition;
    first_partition.status = core::Status::Ok();
    first_partition.results = {{1, 10, 0.95F}, {4, 40, 0.50F}};

    query::VectorScanResponse second_partition;
    second_partition.status = core::Status::Ok();
    second_partition.results = {{2, 20, 0.90F}, {3, 30, 0.80F}};

    const std::vector<query::VectorScanResponse> partition_results ={first_partition, second_partition};

    const query::VectorScanResponse merged_response = query::VectorScanResultMerger::Merge(partition_results, 3);

    ASSERT_TRUE(merged_response.status.IsOk());
    ASSERT_EQ(merged_response.results.size(), 3);

    EXPECT_EQ(merged_response.results[0].embedding_id, 1);
    EXPECT_EQ(merged_response.results[1].embedding_id, 2);
    EXPECT_EQ(merged_response.results[2].embedding_id, 3);
}

/**
 * @brief Verifies merger applies deterministic embedding-id tie breaking.
 */
TEST(VectorScanResultMergerTest, MergeBreaksScoreTiesByEmbeddingId)
{
    query::VectorScanResponse first_partition;
    first_partition.status = core::Status::Ok();
    first_partition.results = {{3, 30, 1.0F}};

    query::VectorScanResponse second_partition;
    second_partition.status = core::Status::Ok();
    second_partition.results = {{1, 10, 1.0F}, {2, 20, 1.0F}};

    const std::vector<query::VectorScanResponse> partition_results = {first_partition, second_partition};

    const query::VectorScanResponse merged_response = query::VectorScanResultMerger::Merge(partition_results, 3);

    ASSERT_TRUE(merged_response.status.IsOk());
    ASSERT_EQ(merged_response.results.size(), 3);

    EXPECT_EQ(merged_response.results[0].embedding_id, 1);
    EXPECT_EQ(merged_response.results[1].embedding_id, 2);
    EXPECT_EQ(merged_response.results[2].embedding_id, 3);
}

/**
 * @brief Verifies merger returns empty results when top-k is zero.
 */
TEST(VectorScanResultMergerTest, MergeReturnsEmptyWhenTopKIsZero)
{
    query::VectorScanResponse partition;
    partition.status = core::Status::Ok();
    partition.results = {{1, 10, 1.0F}};

    const std::vector<query::VectorScanResponse> partition_results ={partition};

    const query::VectorScanResponse merged_response = query::VectorScanResultMerger::Merge(partition_results, 0);

    ASSERT_TRUE(merged_response.status.IsOk());
    EXPECT_TRUE(merged_response.results.empty());
}