#include <gtest/gtest.h>

#include <vector>

#include "core/embedding_record.hpp"
#include "query/query_request.hpp"
#include "query/vector_block_builder.hpp"
#include "query/vector_block_scan_executor.hpp"
#include "query/vector_scan.hpp"

using namespace memoriadb;

namespace
{

/**
 * @brief Builds an embedding record for executor tests.
 *
 * @param embedding_id Embedding identifier.
 * @param content_id Content identifier.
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
 * @brief Builds a cosine query request for executor tests.
 *
 * @param query_vector Query vector.
 * @param top_k Requested top-k.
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

    return request;
}

}  // namespace

/**
 * @brief Verifies planned VectorBlock execution matches direct block scan.
 */
TEST(VectorBlockScanExecutorTest, ExecuteMatchesDirectBlockScan)
{
    const std::vector<core::EmbeddingRecord> candidates ={ MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
                                                           MakeEmbeddingRecord(2, 2, {0.9F, 0.1F, 0.0F}),
                                                           MakeEmbeddingRecord(3, 3, {0.0F, 1.0F, 0.0F}),
                                                           MakeEmbeddingRecord(4, 4, {0.0F, 0.0F, 1.0F})};

    const query::VectorBlock block = query::VectorBlockBuilder::Build(candidates);

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 2);

    query::VectorScanPlan plan;
    plan.strategy = query::VectorScanStrategy::VectorBlockScan;
    plan.worker_count = 1;

    const query::VectorScanResponse expected_response = query::VectorScan::SearchBlock(request, block);

    const query::VectorScanResponse actual_response = query::VectorBlockScanExecutor::Execute(request, block, plan);

    ASSERT_TRUE(expected_response.status.IsOk());
    ASSERT_TRUE(actual_response.status.IsOk());

    ASSERT_EQ(expected_response.results.size(), actual_response.results.size());

    for (std::size_t index = 0; index < expected_response.results.size(); index++)
    {
        EXPECT_EQ(expected_response.results[index].embedding_id, actual_response.results[index].embedding_id);

        EXPECT_EQ(expected_response.results[index].content_id, actual_response.results[index].content_id);

        EXPECT_NEAR(expected_response.results[index].score, actual_response.results[index].score, 0.00001F);
    }
}

/**
 * @brief Verifies partitioned planned execution matches direct block scan.
 */
TEST(VectorBlockScanExecutorTest, ExecutePartitionedPlanMatchesDirectBlockScan)
{
    const std::vector<core::EmbeddingRecord> candidates = { MakeEmbeddingRecord(1, 1, {1.0F, 0.0F, 0.0F}),
                                                            MakeEmbeddingRecord(2, 2, {0.9F, 0.1F, 0.0F}),
                                                            MakeEmbeddingRecord(3, 3, {0.8F, 0.2F, 0.0F}),
                                                            MakeEmbeddingRecord(4, 4, {0.0F, 1.0F, 0.0F}),
                                                            MakeEmbeddingRecord(5, 5, {0.0F, 0.0F, 1.0F})};

    const query::VectorBlock block = query::VectorBlockBuilder::Build(candidates);

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 3);

    query::VectorScanPlan plan;
    plan.strategy = query::VectorScanStrategy::ParallelVectorBlockScan;
    plan.worker_count = 2;

    const query::VectorScanResponse expected_response = query::VectorScan::SearchBlock(request, block);

    const query::VectorScanResponse actual_response = query::VectorBlockScanExecutor::Execute(request, block, plan);

    ASSERT_TRUE(expected_response.status.IsOk());
    ASSERT_TRUE(actual_response.status.IsOk());

    ASSERT_EQ(expected_response.results.size(), actual_response.results.size());

    for (std::size_t index = 0; index < expected_response.results.size(); index++)
    {
        EXPECT_EQ(expected_response.results[index].embedding_id, actual_response.results[index].embedding_id);

        EXPECT_EQ(expected_response.results[index].content_id, actual_response.results[index].content_id);

        EXPECT_NEAR(expected_response.results[index].score, actual_response.results[index].score, 0.00001F);
    }
}

/**
 * @brief Verifies parallel planned execution matches direct block scan.
 */
TEST(VectorBlockScanExecutorTest, ExecuteParallelPlanMatchesDirectBlockScan)
{
    std::vector<core::EmbeddingRecord> candidates;

    for (std::uint32_t index = 0; index < 100; index++)
    {
        candidates.push_back(MakeEmbeddingRecord(index + 1, index + 1, {static_cast<float>(index + 1), 1.0F, 0.0F}));
    }

    const query::VectorBlock block = query::VectorBlockBuilder::Build(candidates);

    const query::QueryRequest request = MakeQueryRequest({1.0F, 0.0F, 0.0F}, 10);

    query::VectorScanPlan plan;
    plan.strategy = query::VectorScanStrategy::ParallelVectorBlockScan;
    plan.worker_count = 4;

    const query::VectorScanResponse expected_response = query::VectorScan::SearchBlock(request, block);

    const query::VectorScanResponse actual_response = query::VectorBlockScanExecutor::Execute(request, block, plan);

    ASSERT_TRUE(expected_response.status.IsOk());
    ASSERT_TRUE(actual_response.status.IsOk());
    ASSERT_EQ(expected_response.results.size(), actual_response.results.size());

    for (std::size_t index = 0; index < expected_response.results.size(); index++)
    {
        EXPECT_EQ(expected_response.results[index].embedding_id, actual_response.results[index].embedding_id);

        EXPECT_EQ(expected_response.results[index].content_id, actual_response.results[index].content_id);

        EXPECT_NEAR(expected_response.results[index].score, actual_response.results[index].score, 0.00001F);
    }
}