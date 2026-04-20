#include <gtest/gtest.h>

#include "query/query_engine_impl.hpp"
#include "storage/memory/append_only_in_memory_content_store.hpp"
#include "storage/memory/append_only_in_memory_embedding_store.hpp"

using namespace memoriadb;

TEST(QueryEngineSmokeTest, BasicSearch)
{
    storage::AppendOnlyInMemoryContentStore content_store;
    storage::AppendOnlyInMemoryEmbeddingStore embedding_store;

    query::QueryEngineImpl query_engine(content_store,
                                        embedding_store);

    core::ContentRecord content;
    content.content_id = 1;
    content.tenant_id = "tenant_1";
    content.app_id = "app_1";
    content.agent_id = "agent_1";
    content.user_id = "user_1";
    content.session_id = "session_1";
    content.external_object_id = "content_1";
    content.modality = core::Modality::Text;
    content.raw_text = "MemoriaDB architecture design";
    content.created_at = 100;
    content.updated_at = 100;
    content.version_number = 1;

    core::Status content_insert_status = content_store.AppendContentRecord(content);
    ASSERT_TRUE(content_insert_status.IsOk());

    core::EmbeddingRecord embedding;
    embedding.embedding_id = 1;
    embedding.content_id = 1;
    embedding.embedding_space_id = "test_space";
    embedding.embedding_model = "test_model";
    embedding.dimension = 3;
    embedding.distance_metric = core::DistanceMetric::Cosine;
    embedding.modality_projection = "text";
    embedding.source_field = "raw_text";
    embedding.vector = {1.0F, 0.0F, 0.0F};
    embedding.created_at = 100;

    core::Status embedding_insert_status = embedding_store.AppendEmbeddingRecord(embedding);
    ASSERT_TRUE(embedding_insert_status.IsOk());

    query::QueryRequest request;
    request.query_vector = {1.0F, 0.0F, 0.0F};
    request.embedding_space_id = "test_space";
    request.dimension = 3;
    request.distance_metric = core::DistanceMetric::Cosine;
    request.top_k = 5;
    request.tenant_id = "tenant_1";
    request.app_id = "app_1";
    request.agent_id = "agent_1";
    request.user_id = "user_1";
    request.session_id = "session_1";

    api::SearchResult result = query_engine.Search(request);

    ASSERT_TRUE(result.status.IsOk());
    ASSERT_FALSE(result.response.results.empty());

    EXPECT_EQ(result.response.results[0].content_id, 1);
    EXPECT_EQ(result.response.results[0].modality, core::Modality::Text);
    ASSERT_TRUE(result.response.results[0].snippet.has_value());
    EXPECT_EQ(result.response.results[0].snippet.value(), "MemoriaDB architecture design");
}