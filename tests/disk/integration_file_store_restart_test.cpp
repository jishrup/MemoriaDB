#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core/content_record.hpp"
#include "core/embedding_record.hpp"
#include "core/relationship.hpp"
#include "storage/disk/append_only_file_content_store.hpp"
#include "storage/disk/append_only_file_embedding_store.hpp"
#include "storage/disk/append_only_file_relationship_store.hpp"
#include "storage/disk/file_store_config.hpp"

using namespace memoriadb;

/**
 * @brief Removes a directory recursively if it exists.
 *
 * @param path Directory path to remove.
 */
static void RemoveDirectoryIfExists(const std::filesystem::path& path)
{
    std::error_code error_code;
    std::filesystem::remove_all(path, error_code);
}

/**
 * @brief Builds a standard FileStoreConfig for disk persistence tests.
 *
 * @param root_data_directory Test root directory.
 * @return storage::FileStoreConfig Config object.
 */
static storage::FileStoreConfig MakeFileStoreConfig(const std::filesystem::path& root_data_directory)
{
    storage::FileStoreConfig config;
    config.root_data_directory = root_data_directory;
    config.max_segment_size_bytes = 64ULL * 1024ULL * 1024ULL;
    config.write_buffer_size_bytes = 64ULL * 1024ULL;
    config.flush_on_append = true;
    config.fsync_on_append = false;
    return config;
}

/**
 * @brief Builds a valid ContentRecord for integration persistence testing.
 *
 * @param content_id Internal content identifier.
 * @param tenant_id Tenant identifier.
 * @param external_object_id Stable external object identifier.
 * @param raw_text Raw text payload.
 * @param version_number Logical version number.
 * @param created_at Creation timestamp.
 * @param supersedes_content_id Optional superseded content id.
 * @return core::ContentRecord Fully populated content record.
 */
static core::ContentRecord MakeContentRecord(core::ContentId content_id,
                                             const core::TenantId& tenant_id,
                                             const core::ExternalObjectId& external_object_id,
                                             const std::string& raw_text,
                                             std::uint32_t version_number,
                                             core::Timestamp created_at,
                                             std::optional<core::ContentId> supersedes_content_id = std::nullopt)
{
    core::ContentRecord record;
    record.content_id = content_id;
    record.tenant_id = tenant_id;
    record.app_id = "app_1";
    record.agent_id = "agent_1";
    record.user_id = "user_1";
    record.session_id = "session_1";
    record.external_object_id = external_object_id;
    record.modality = core::Modality::Text;
    record.raw_text = raw_text;
    record.blob_ref = std::nullopt;
    record.metadata =
    {
        {"project", "memoriadb"},
        {"type", "integration"}
    };
    record.provenance =
    {
        {"source", "integration_test"}
    };
    record.created_at = created_at;
    record.updated_at = created_at;
    record.valid_from = std::nullopt;
    record.valid_to = std::nullopt;
    record.version_number = version_number;
    record.supersedes_content_id = supersedes_content_id;
    record.importance_score = 0.75F;
    record.importance_source = "client";
    record.pinned = false;
    record.access_count = 0;
    record.last_accessed_at = 0;

    return record;
}

/**
 * @brief Builds a valid EmbeddingRecord for integration persistence testing.
 *
 * @param embedding_id Embedding identifier.
 * @param content_id Linked content identifier.
 * @param dimension Vector dimension.
 * @return core::EmbeddingRecord Fully populated embedding record.
 */
static core::EmbeddingRecord MakeEmbeddingRecord(core::EmbeddingId embedding_id,
                                                 core::ContentId content_id,
                                                 std::uint32_t dimension)
{
    core::EmbeddingRecord record;
    record.embedding_id = embedding_id;
    record.content_id = content_id;
    record.embedding_space_id = "text_space";
    record.embedding_model = "test_model";
    record.dimension = dimension;
    record.distance_metric = core::DistanceMetric::Cosine;
    record.modality_projection = "text";
    record.source_field = "body";
    record.vector = std::vector<float>(dimension, 0.5F);
    record.created_at = 100;

    return record;
}

/**
 * @brief Builds a valid Relationship for integration persistence testing.
 *
 * @param source_content_id Source content identifier.
 * @param target_content_id Target content identifier.
 * @param relationship_type Relationship type.
 * @param created_at Creation timestamp.
 * @return core::Relationship Fully populated relationship.
 */
static core::Relationship MakeRelationship(core::ContentId source_content_id,
                                           core::ContentId target_content_id,
                                           const std::string& relationship_type,
                                           core::Timestamp created_at)
{
    core::Relationship relationship;
    relationship.source_content_id = source_content_id;
    relationship.target_content_id = target_content_id;
    relationship.relationship_type = relationship_type;
    relationship.created_at = created_at;

    return relationship;
}

TEST(FileStoreRestartIntegrationTest, ReloadsContentEmbeddingsAndRelationshipsTogether)
{
    const std::filesystem::path test_root = "test_data/disk/integration_restart";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);
    const core::TenantId tenant_id = "tenant_1";

    const core::ContentRecord content_1 = MakeContentRecord(1, tenant_id, "external_content_1", "First content", 1, 100);

    const core::ContentRecord content_2 = MakeContentRecord(2, tenant_id, "external_content_2", "Second content", 1, 200);

    const core::EmbeddingRecord embedding_1 = MakeEmbeddingRecord(1, content_1.content_id, 8);

    const core::EmbeddingRecord embedding_2 = MakeEmbeddingRecord(2, content_1.content_id, 8);

    const core::EmbeddingRecord embedding_3 = MakeEmbeddingRecord(3, content_2.content_id, 8);

    const core::Relationship relationship_1 = MakeRelationship(content_1.content_id, content_2.content_id, "references", 1000);

    const core::Relationship relationship_2 = MakeRelationship(content_2.content_id, content_1.content_id, "derived_from", 1100);

    {
        storage::AppendOnlyFileContentStore content_store(tenant_id, config);
        storage::AppendOnlyFileEmbeddingStore embedding_store(tenant_id, config);
        storage::AppendOnlyFileRelationshipStore relationship_store(tenant_id, config);

        ASSERT_TRUE(content_store.AppendContentRecord(content_1).IsOk());
        ASSERT_TRUE(content_store.AppendContentRecord(content_2).IsOk());

        ASSERT_TRUE(embedding_store.AppendEmbeddingRecord(embedding_1).IsOk());
        ASSERT_TRUE(embedding_store.AppendEmbeddingRecord(embedding_2).IsOk());
        ASSERT_TRUE(embedding_store.AppendEmbeddingRecord(embedding_3).IsOk());

        ASSERT_TRUE(relationship_store.AppendRelationship(relationship_1).IsOk());
        ASSERT_TRUE(relationship_store.AppendRelationship(relationship_2).IsOk());
    }

    {
        storage::AppendOnlyFileContentStore reloaded_content_store(tenant_id, config);
        storage::AppendOnlyFileEmbeddingStore reloaded_embedding_store(tenant_id, config);
        storage::AppendOnlyFileRelationshipStore reloaded_relationship_store(tenant_id, config);

        const storage::GetContentRecordResult content_result_1 = reloaded_content_store.GetContentRecordById(content_1.content_id);

        ASSERT_TRUE(content_result_1.status.IsOk());
        ASSERT_TRUE(content_result_1.record.has_value());
        EXPECT_EQ(content_result_1.record->content_id, content_1.content_id);
        ASSERT_TRUE(content_result_1.record->raw_text.has_value());
        EXPECT_EQ(content_result_1.record->raw_text.value(), content_1.raw_text.value());

        const storage::GetContentRecordResult content_result_2 = reloaded_content_store.GetContentRecordById(content_2.content_id);

        ASSERT_TRUE(content_result_2.status.IsOk());
        ASSERT_TRUE(content_result_2.record.has_value());
        EXPECT_EQ(content_result_2.record->content_id, content_2.content_id);
        ASSERT_TRUE(content_result_2.record->raw_text.has_value());
        EXPECT_EQ(content_result_2.record->raw_text.value(), content_2.raw_text.value());

        const storage::GetEmbeddingRecordResult embedding_result_1 = reloaded_embedding_store.GetEmbeddingRecordById(embedding_1.embedding_id);

        ASSERT_TRUE(embedding_result_1.status.IsOk());
        ASSERT_TRUE(embedding_result_1.record.has_value());
        EXPECT_EQ(embedding_result_1.record->content_id, content_1.content_id);

        const storage::GetEmbeddingRecordsResult embeddings_for_content_1 = reloaded_embedding_store.GetEmbeddingRecordsByContentId(content_1.content_id);

        ASSERT_TRUE(embeddings_for_content_1.status.IsOk());
        EXPECT_EQ(embeddings_for_content_1.records.size(), 2);

        const storage::GetEmbeddingRecordsResult embeddings_for_content_2 = reloaded_embedding_store.GetEmbeddingRecordsByContentId(content_2.content_id);

        ASSERT_TRUE(embeddings_for_content_2.status.IsOk());
        EXPECT_EQ(embeddings_for_content_2.records.size(), 1);

        const storage::GetRelationshipsResult relationships_from_content_1 = reloaded_relationship_store.GetRelationshipsBySourceContentId(content_1.content_id);

        ASSERT_TRUE(relationships_from_content_1.status.IsOk());
        ASSERT_EQ(relationships_from_content_1.relationships.size(), 1);
        EXPECT_EQ(relationships_from_content_1.relationships[0].target_content_id, content_2.content_id);
        EXPECT_EQ(relationships_from_content_1.relationships[0].relationship_type, "references");

        const storage::GetRelationshipsResult relationships_to_content_1 = reloaded_relationship_store.GetRelationshipsByTargetContentId(content_1.content_id);

        ASSERT_TRUE(relationships_to_content_1.status.IsOk());
        ASSERT_EQ(relationships_to_content_1.relationships.size(), 1);
        EXPECT_EQ(relationships_to_content_1.relationships[0].source_content_id, content_2.content_id);
        EXPECT_EQ(relationships_to_content_1.relationships[0].relationship_type, "derived_from");

        const storage::GetContentRecordResult latest_content_lookup = reloaded_content_store.GetLatestContentRecordByExternalObjectId(content_1.tenant_id,
                                                                                                                                      content_1.app_id,
                                                                                                                                      content_1.agent_id,
                                                                                                                                      content_1.user_id,
                                                                                                                                      content_1.session_id,
                                                                                                                                      content_1.external_object_id);

        ASSERT_TRUE(latest_content_lookup.status.IsOk());
        ASSERT_TRUE(latest_content_lookup.record.has_value());
        EXPECT_EQ(latest_content_lookup.record->content_id, content_1.content_id);
    }

    const std::filesystem::path tenant_directory = test_root / "tenant_tenant_1";

    EXPECT_TRUE(std::filesystem::exists(tenant_directory));
    EXPECT_TRUE(std::filesystem::exists(tenant_directory / "content_segment_000001.mem"));
    EXPECT_TRUE(std::filesystem::exists(tenant_directory / "embedding_segment_000001.mem"));
    EXPECT_TRUE(std::filesystem::exists(tenant_directory / "relationship_segment_000001.mem"));

    RemoveDirectoryIfExists(test_root);
}