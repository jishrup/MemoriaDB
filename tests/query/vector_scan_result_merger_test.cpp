#include <gtest/gtest.h>

#include <vector>

#include "query/query_request.hpp"
#include "query/vector_scan_result_merger.hpp"

using namespace memoriadb;

/**
 * @brief Builds a scan result for merger tests.
 *
 * @param embedding_id Embedding identifier.
 * @param content_id Content identifier.
 * @param score Result score.
 * @return query::VectorScanResult Scan result.
 */
query::VectorScanResult MakeScanResult(core::EmbeddingId embedding_id,
                                       core::ContentId content_id,
                                       float score)
{
    query::VectorScanResult result;
    result.embedding_id = embedding_id;
    result.content_id = content_id;
    result.score = score;

    return result;
}

/**
 * @brief Builds a successful vector scan response for merger tests.
 *
 * @param results Scan results.
 * @return query::VectorScanResponse Scan response.
 */
query::VectorScanResponse MakeScanResponse(const std::vector<query::VectorScanResult>& results)
{
    query::VectorScanResponse response;
    response.status = core::Status::Ok();
    response.results = results;

    return response;
}

/**
 * @brief Builds a query request with the provided top-k value.
 *
 * @param top_k Requested top-k.
 * @return query::QueryRequest Query request.
 */
query::QueryRequest MakeQueryRequest(std::uint32_t top_k)
{
    query::QueryRequest request;
    request.top_k = top_k;

    return request;
}

/**
 * @brief Verifies merger returns empty results when top-k is zero.
 */
TEST(VectorScanResultMergerTest, MergeReturnsEmptyWhenTopKIsZero)
{
    const query::QueryRequest request = MakeQueryRequest(0);

    const std::vector<query::VectorScanResponse> partition_responses ={MakeScanResponse({MakeScanResult(1, 10, 1.0F)})};

    const query::VectorScanResponse response = query::VectorScanResultMerger::Merge(request, partition_responses);

    ASSERT_TRUE(response.status.IsOk());
    EXPECT_TRUE(response.results.empty());
}

/**
 * @brief Verifies merger combines partition results and keeps only final top-k.
 */
TEST(VectorScanResultMergerTest, MergeKeepsOnlyFinalTopKResults)
{
    const query::QueryRequest request = MakeQueryRequest(3);

    const std::vector<query::VectorScanResponse> partition_responses ={ MakeScanResponse({MakeScanResult(4, 40, 0.70F), MakeScanResult(2, 20, 0.90F)}),
                                                                        MakeScanResponse({MakeScanResult(3, 30, 0.80F), MakeScanResult(1, 10, 1.00F)})};

    const query::VectorScanResponse response = query::VectorScanResultMerger::Merge(request, partition_responses);

    ASSERT_TRUE(response.status.IsOk());
    ASSERT_EQ(response.results.size(), 3);

    EXPECT_EQ(response.results[0].embedding_id, 1);
    EXPECT_EQ(response.results[1].embedding_id, 2);
    EXPECT_EQ(response.results[2].embedding_id, 3);
}

/**
 * @brief Verifies merger uses embedding id for deterministic tie-breaking.
 */
TEST(VectorScanResultMergerTest, MergeBreaksScoreTiesByEmbeddingId)
{
    const query::QueryRequest request = MakeQueryRequest(3);

    const std::vector<query::VectorScanResponse> partition_responses = { MakeScanResponse({MakeScanResult(3, 30, 1.0F), MakeScanResult(1, 10, 1.0F)}),
                                                                         MakeScanResponse({MakeScanResult(2, 20, 1.0F)})};

    const query::VectorScanResponse response = query::VectorScanResultMerger::Merge(request, partition_responses);

    ASSERT_TRUE(response.status.IsOk());
    ASSERT_EQ(response.results.size(), 3);

    EXPECT_EQ(response.results[0].embedding_id, 1);
    EXPECT_EQ(response.results[1].embedding_id, 2);
    EXPECT_EQ(response.results[2].embedding_id, 3);
}