#include <gtest/gtest.h>

#include <vector>

#include "core/embedding_record.hpp"
#include "query/query_request.hpp"
#include "query/vector_block_builder.hpp"
#include "query/vector_scan.hpp"

using namespace memoriadb;

namespace
{

/**
 * @brief Builds an embedding record for vector scan tests.
 *
 * @param embedding_id Embedding identifier.
 * @param content_id Linked content identifier.
 * @param vector Embedding vector.
 * @return core::EmbeddingRecord Embedding record.
 */
core::EmbeddingRecord MakeEmbeddingRecord(core::EmbeddingId embedding_id,
                                          core::ContentId content_id,
                                          const std::vector<float>& vector)
{
    core::EmbeddingRecord record;
    record.embedding_id = embedding_id;
    record.content_id = content_id;
    record.embedding_space_id = "test_space";
    record.embedding_model = "test_model";
    record.dimension = static_cast<std::uint32_t>(vector.size());
    record.distance_metric = core::DistanceMetric::Cosine;
    record.modality_projection = "text";
    record.source_field = "raw_text";
    record.vector = vector;
    record.created_at = 100;

    return record;
}

/**
 * @brief Builds a cosine query request for vector scan tests.
 *
 * @param query_vector Query vector.
 * @param top_k Number of requested results.
 * @return query::QueryRequest Query request.
 */
query::QueryRequest MakeQueryRequest(const std::vector<float>& query_vector,
                                     std::uint32_t top_k)
{
    query::QueryRequest request;
    request.query_vector = query_vector;
    request.embedding_space_id = "test_space";
    request.dimension = static_cast<std::uint32_t>(query_vector.size());
    request.distance_metric = core::DistanceMetric::Cosine;
    request.top_k = top_k;
    request.tenant_id = "tenant_1";
    request.app_id = "app_1";
    request.agent_id = "agent_1";
    request.user_id = "user_1";
    request.session_id = "session_1";

    return request;
}

}  // namespace

/**
 * @brief Verifies VectorScan returns only requested top-k results.
 */
TEST(VectorScanTopKTest, SearchReturnsOnlyTopKResults)
{
    const std::vector<core::EmbeddingRecord> candidates =
    {
        MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
        MakeEmbeddingRecord(2, 2, {0.9F, 0.1F, 0.0F}),
        MakeEmbeddingRecord(3, 3, {0.0F, 1.0F, 0.0F}),
        MakeEmbeddingRecord(4, 4, {0.0F, 0.0F, 1.0F})
    };

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 2);

    const query::VectorScanResponse response = query::VectorScan::Search(request, candidates);

    ASSERT_TRUE(response.status.IsOk());
    ASSERT_EQ(response.results.size(), 2);

    EXPECT_EQ(response.results[0].embedding_id, 1);
    EXPECT_EQ(response.results[1].embedding_id, 2);
}

/**
 * @brief Verifies VectorScan tie-breaking is deterministic.
 */
TEST(VectorScanTopKTest, SearchBreaksScoreTiesByEmbeddingId)
{
    const std::vector<core::EmbeddingRecord> candidates =
    {
        MakeEmbeddingRecord(3, 3, {1.0F, 0.0F, 0.0F}),
        MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
        MakeEmbeddingRecord(2, 2, {1.0F, 0.0F, 0.0F})
    };

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 3);

    const query::VectorScanResponse response = query::VectorScan::Search(request, candidates);

    ASSERT_TRUE(response.status.IsOk());
    ASSERT_EQ(response.results.size(), 3);

    EXPECT_EQ(response.results[0].embedding_id, 1);
    EXPECT_EQ(response.results[1].embedding_id, 2);
    EXPECT_EQ(response.results[2].embedding_id, 3);
}

/**
 * @brief Verifies VectorScan returns all candidates when top-k exceeds candidate count.
 */
TEST(VectorScanTopKTest, SearchReturnsAllCandidatesWhenTopKIsLargerThanInput)
{
    const std::vector<core::EmbeddingRecord> candidates =
    {
        MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
        MakeEmbeddingRecord(2, 2, {0.0F, 1.0F, 0.0F})
    };

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 10);

    const query::VectorScanResponse response = query::VectorScan::Search(request, candidates);

    ASSERT_TRUE(response.status.IsOk());
    ASSERT_EQ(response.results.size(), 2);

    EXPECT_EQ(response.results[0].embedding_id, 1);
    EXPECT_EQ(response.results[1].embedding_id, 2);
}

/**
 * @brief Verifies block scan returns the same top-k result ordering as record scan.
 */
TEST(VectorScanTopKTest, SearchBlockMatchesRecordSearchOrdering)
{
    const std::vector<core::EmbeddingRecord> candidates =
    {
        MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
        MakeEmbeddingRecord(2, 2, {0.9F, 0.1F, 0.0F}),
        MakeEmbeddingRecord(3, 3, {0.0F, 1.0F, 0.0F}),
        MakeEmbeddingRecord(4, 4, {0.0F, 0.0F, 1.0F})
    };

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 2);

    const query::VectorScanResponse record_response = query::VectorScan::Search(request, candidates);

    const query::VectorBlock block = query::VectorBlockBuilder::Build(candidates);

    const query::VectorScanResponse block_response = query::VectorScan::SearchBlock(request, block);

    ASSERT_TRUE(record_response.status.IsOk());
    ASSERT_TRUE(block_response.status.IsOk());

    ASSERT_EQ(record_response.results.size(), block_response.results.size());

    for (std::size_t index = 0; index < record_response.results.size(); index++)
    {
        EXPECT_EQ(record_response.results[index].embedding_id, block_response.results[index].embedding_id);

        EXPECT_EQ(record_response.results[index].content_id, block_response.results[index].content_id);

        EXPECT_NEAR(record_response.results[index].score, block_response.results[index].score, 0.00001F);
    }
}

/**
 * @brief Verifies block partition scan returns results only from the requested range.
 */
TEST(VectorScanTopKTest, SearchBlockPartitionScansOnlyRequestedRange)
{
    const std::vector<core::EmbeddingRecord> candidates =
    {
        MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
        MakeEmbeddingRecord(2, 2, {0.9F, 0.1F, 0.0F}),
        MakeEmbeddingRecord(3, 3, {0.0F, 1.0F, 0.0F}),
        MakeEmbeddingRecord(4, 4, {0.0F, 0.0F, 1.0F})
    };

    const query::VectorBlock block =
        query::VectorBlockBuilder::Build(candidates);

    const query::QueryRequest request =
        MakeQueryRequest({1.0F, 0.0F, 0.0F}, 2);

    const query::VectorScanResponse response =
        query::VectorScan::SearchBlockPartition(request, block, 2, 4);

    ASSERT_TRUE(response.status.IsOk());
    ASSERT_EQ(response.results.size(), 2);

    EXPECT_EQ(response.results[0].embedding_id, 3);
    EXPECT_EQ(response.results[1].embedding_id, 4);
}

/**
 * @brief Verifies full-range partition scan matches normal block scan.
 */
TEST(VectorScanTopKTest, SearchBlockPartitionMatchesFullBlockScan)
{
    const std::vector<core::EmbeddingRecord> candidates =
    {
        MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
        MakeEmbeddingRecord(2, 2, {0.9F, 0.1F, 0.0F}),
        MakeEmbeddingRecord(3, 3, {0.0F, 1.0F, 0.0F}),
        MakeEmbeddingRecord(4, 4, {0.0F, 0.0F, 1.0F})
    };

    const query::VectorBlock block = query::VectorBlockBuilder::Build(candidates);

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 2);

    const query::VectorScanResponse full_response = query::VectorScan::SearchBlock(request, block);

    const query::VectorScanResponse partition_response = query::VectorScan::SearchBlockPartition(request, block, 0, block.vector_count);

    ASSERT_TRUE(full_response.status.IsOk());
    ASSERT_TRUE(partition_response.status.IsOk());

    ASSERT_EQ(full_response.results.size(), partition_response.results.size());

    for (std::size_t index = 0; index < full_response.results.size(); index++)
    {
        EXPECT_EQ(full_response.results[index].embedding_id,
                  partition_response.results[index].embedding_id);

        EXPECT_EQ(full_response.results[index].content_id,
                  partition_response.results[index].content_id);

        EXPECT_NEAR(full_response.results[index].score,
                    partition_response.results[index].score,
                    0.00001F);
    }
}