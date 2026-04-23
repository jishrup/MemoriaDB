#include <filesystem>
#include <vector>

#include <gtest/gtest.h>

#include "core/relationship.hpp"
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
 * @brief Builds a valid Relationship for persistence testing.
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

TEST(AppendOnlyFileRelationshipStoreSmokeTest, PersistAndReloadSingleRelationship)
{
    const std::filesystem::path test_root = "test_data/disk/relationship_single";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::Relationship expected_relationship = MakeRelationship(100, 200, "derived_from", 1000);

    {
        storage::AppendOnlyFileRelationshipStore store("tenant_1", config);

        const core::Status append_status = store.AppendRelationship(expected_relationship);
        ASSERT_TRUE(append_status.IsOk());
    }

    {
        storage::AppendOnlyFileRelationshipStore reloaded_store("tenant_1", config);

        const storage::GetRelationshipsResult source_result = reloaded_store.GetRelationshipsBySourceContentId(100);

        ASSERT_TRUE(source_result.status.IsOk());
        ASSERT_EQ(source_result.relationships.size(), 1);

        EXPECT_EQ(source_result.relationships[0].source_content_id, expected_relationship.source_content_id);
        EXPECT_EQ(source_result.relationships[0].target_content_id, expected_relationship.target_content_id);
        EXPECT_EQ(source_result.relationships[0].relationship_type, expected_relationship.relationship_type);
        EXPECT_EQ(source_result.relationships[0].created_at, expected_relationship.created_at);

        const storage::GetRelationshipsResult target_result = reloaded_store.GetRelationshipsByTargetContentId(200);

        ASSERT_TRUE(target_result.status.IsOk());
        ASSERT_EQ(target_result.relationships.size(), 1);

        EXPECT_EQ(target_result.relationships[0].source_content_id, expected_relationship.source_content_id);
        EXPECT_EQ(target_result.relationships[0].target_content_id, expected_relationship.target_content_id);
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileRelationshipStoreSmokeTest, MultipleRelationshipsPersistAcrossRestart)
{
    const std::filesystem::path test_root = "test_data/disk/relationship_multi";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::Relationship relationship_1 = MakeRelationship(100, 200, "derived_from", 1000);
    const core::Relationship relationship_2 = MakeRelationship(100, 300, "summarizes", 1100);
    const core::Relationship relationship_3 = MakeRelationship(400, 200, "references", 1200);

    {
        storage::AppendOnlyFileRelationshipStore store("tenant_1", config);

        ASSERT_TRUE(store.AppendRelationship(relationship_1).IsOk());
        ASSERT_TRUE(store.AppendRelationship(relationship_2).IsOk());
        ASSERT_TRUE(store.AppendRelationship(relationship_3).IsOk());
    }

    {
        storage::AppendOnlyFileRelationshipStore reloaded_store("tenant_1", config);

        const storage::GetRelationshipsResult source_result_100 = reloaded_store.GetRelationshipsBySourceContentId(100);

        ASSERT_TRUE(source_result_100.status.IsOk());
        EXPECT_EQ(source_result_100.relationships.size(), 2);

        const storage::GetRelationshipsResult target_result_200 = reloaded_store.GetRelationshipsByTargetContentId(200);

        ASSERT_TRUE(target_result_200.status.IsOk());
        EXPECT_EQ(target_result_200.relationships.size(), 2);
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileRelationshipStoreSmokeTest, EmptyLookupReturnsEmptyVector)
{
    const std::filesystem::path test_root = "test_data/disk/relationship_empty";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    {
        storage::AppendOnlyFileRelationshipStore store("tenant_1", config);

        const storage::GetRelationshipsResult source_result = store.GetRelationshipsBySourceContentId(999);

        ASSERT_TRUE(source_result.status.IsOk());
        EXPECT_TRUE(source_result.relationships.empty());

        const storage::GetRelationshipsResult target_result = store.GetRelationshipsByTargetContentId(999);

        ASSERT_TRUE(target_result.status.IsOk());
        EXPECT_TRUE(target_result.relationships.empty());
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileRelationshipStoreSmokeTest, SegmentFileCreated)
{
    const std::filesystem::path test_root = "test_data/disk/relationship_file_check";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::Relationship relationship = MakeRelationship(1, 2, "links_to", 100);

    {
        storage::AppendOnlyFileRelationshipStore store("tenant_1", config);

        const core::Status append_status = store.AppendRelationship(relationship);
        ASSERT_TRUE(append_status.IsOk());
    }

    const std::filesystem::path expected_segment_path = test_root / "tenant_tenant_1" / "relationship_segment_000001.mem";

    EXPECT_TRUE(std::filesystem::exists(expected_segment_path));

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileRelationshipStoreSmokeTest, SegmentRolloverCreatesSecondSegment)
{
    const std::filesystem::path test_root = "test_data/disk/relationship_rollover";
    RemoveDirectoryIfExists(test_root);

    storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    // Force rollover aggressively for this test only.
    config.max_segment_size_bytes = 256;

    {
        storage::AppendOnlyFileRelationshipStore store("tenant_1", config);

        for (int index = 1; index <= 50; index++)
        {
            const core::Relationship relationship = MakeRelationship(static_cast<core::ContentId>(index),
                                                                     static_cast<core::ContentId>(index + 1000),
                                                                     "related_to",
                                                                     static_cast<core::Timestamp>(1000 + index));

            ASSERT_TRUE(store.AppendRelationship(relationship).IsOk());
        }
    }

    const std::filesystem::path tenant_directory = test_root / "tenant_tenant_1";

    ASSERT_TRUE(std::filesystem::exists(tenant_directory));

    const std::filesystem::path first_segment = tenant_directory / "relationship_segment_000001.mem";

    const std::filesystem::path second_segment = tenant_directory / "relationship_segment_000002.mem";

    EXPECT_TRUE(std::filesystem::exists(first_segment));
    EXPECT_TRUE(std::filesystem::exists(second_segment));

    {
        storage::AppendOnlyFileRelationshipStore reloaded_store("tenant_1", config);

        const storage::GetRelationshipsResult source_result = reloaded_store.GetRelationshipsBySourceContentId(1);

        ASSERT_TRUE(source_result.status.IsOk());
        ASSERT_EQ(source_result.relationships.size(), 1);

        const storage::GetRelationshipsResult target_result = reloaded_store.GetRelationshipsByTargetContentId(1001);

        ASSERT_TRUE(target_result.status.IsOk());
        ASSERT_EQ(target_result.relationships.size(), 1);
    }

    RemoveDirectoryIfExists(test_root);
}