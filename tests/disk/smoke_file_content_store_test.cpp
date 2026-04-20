#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core/content_record.hpp"
#include "storage/disk/append_only_file_content_store.hpp"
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
 * @brief Builds a valid ContentRecord for persistence testing.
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
        {"type", "design"}
    };
    record.provenance =
    {
        {"source", "unit_test"}
    };
    record.created_at = created_at;
    record.updated_at = created_at;
    record.valid_from = std::nullopt;
    record.valid_to = std::nullopt;
    record.version_number = version_number;
    record.supersedes_content_id = supersedes_content_id;
    record.importance_score = 0.5F;
    record.importance_source = "client";
    record.pinned = false;
    record.access_count = 0;
    record.last_accessed_at = 0;

    return record;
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

TEST(AppendOnlyFileContentStoreSmokeTest, PersistsMultipleRecordsAcrossRestart)
{
    const std::filesystem::path test_root = "test_data/disk/content_store_smoke_multi";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::ContentRecord record_1 = MakeContentRecord(1, "tenant_1", "external_object_1", "First persistent record", 1, 100);

    const core::ContentRecord record_2 = MakeContentRecord(2, "tenant_1", "external_object_2", "Second persistent record", 1, 200);

    {
        storage::AppendOnlyFileContentStore store("tenant_1", config);

        const core::Status append_status_1 = store.AppendContentRecord(record_1);
        ASSERT_TRUE(append_status_1.IsOk());

        const core::Status append_status_2 = store.AppendContentRecord(record_2);
        ASSERT_TRUE(append_status_2.IsOk());
    }

    {
        storage::AppendOnlyFileContentStore reloaded_store("tenant_1", config);

        const storage::GetContentRecordResult by_id_result_1 = reloaded_store.GetContentRecordById(record_1.content_id);

        ASSERT_TRUE(by_id_result_1.status.IsOk());
        ASSERT_TRUE(by_id_result_1.record.has_value());
        EXPECT_EQ(by_id_result_1.record->content_id, record_1.content_id);
        ASSERT_TRUE(by_id_result_1.record->raw_text.has_value());
        EXPECT_EQ(by_id_result_1.record->raw_text.value(), record_1.raw_text.value());

        const storage::GetContentRecordResult by_id_result_2 = reloaded_store.GetContentRecordById(record_2.content_id);

        ASSERT_TRUE(by_id_result_2.status.IsOk());
        ASSERT_TRUE(by_id_result_2.record.has_value());
        EXPECT_EQ(by_id_result_2.record->content_id, record_2.content_id);
        ASSERT_TRUE(by_id_result_2.record->raw_text.has_value());
        EXPECT_EQ(by_id_result_2.record->raw_text.value(), record_2.raw_text.value());

        const storage::GetContentRecordResult latest_result = reloaded_store.GetLatestContentRecordByExternalObjectId(record_2.tenant_id,
                                                                                                                      record_2.app_id,
                                                                                                                      record_2.agent_id,
                                                                                                                      record_2.user_id,
                                                                                                                      record_2.session_id,
                                                                                                                      record_2.external_object_id);

        ASSERT_TRUE(latest_result.status.IsOk());
        ASSERT_TRUE(latest_result.record.has_value());
        EXPECT_EQ(latest_result.record->content_id, record_2.content_id);
    }

    const std::filesystem::path expected_segment_path = test_root / "tenant_tenant_1" / "content_segment_000001.mem";
    EXPECT_TRUE(std::filesystem::exists(expected_segment_path));

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileContentStoreSmokeTest, LatestExternalLookupReturnsNewestVersionAfterRestart)
{
    const std::filesystem::path test_root = "test_data/disk/content_store_smoke_latest";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::ContentRecord version_1 = MakeContentRecord(10, "tenant_1", "shared_external_id", "Version one", 1, 100);

    const core::ContentRecord version_2 = MakeContentRecord(11, "tenant_1", "shared_external_id", "Version two", 2, 200, 10);

    {
        storage::AppendOnlyFileContentStore store("tenant_1", config);

        const core::Status append_status_1 = store.AppendContentRecord(version_1);
        ASSERT_TRUE(append_status_1.IsOk());

        const core::Status append_status_2 = store.AppendContentRecord(version_2);
        ASSERT_TRUE(append_status_2.IsOk());
    }

    {
        storage::AppendOnlyFileContentStore reloaded_store("tenant_1", config);

        const storage::GetContentRecordResult latest_result = reloaded_store.GetLatestContentRecordByExternalObjectId(version_2.tenant_id,
                                                                                                                      version_2.app_id,
                                                                                                                      version_2.agent_id,
                                                                                                                      version_2.user_id,
                                                                                                                      version_2.session_id,
                                                                                                                      version_2.external_object_id);

        ASSERT_TRUE(latest_result.status.IsOk());
        ASSERT_TRUE(latest_result.record.has_value());
        EXPECT_EQ(latest_result.record->content_id, version_2.content_id);
        EXPECT_EQ(latest_result.record->version_number, version_2.version_number);
        ASSERT_TRUE(latest_result.record->raw_text.has_value());
        EXPECT_EQ(latest_result.record->raw_text.value(), version_2.raw_text.value());
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileContentStoreSmokeTest, TenantIsolationRejectsMismatchedTenantWrites)
{
    const std::filesystem::path test_root = "test_data/disk/content_store_smoke_tenant";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::ContentRecord wrong_tenant_record = MakeContentRecord(100, "tenant_2", "tenant_two_object", "Wrong tenant record", 1, 100);

    {
        storage::AppendOnlyFileContentStore store("tenant_1", config);

        const core::Status append_status = store.AppendContentRecord(wrong_tenant_record);
        ASSERT_FALSE(append_status.IsOk());
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileContentStoreSmokeTest, DuplicateContentIdIsRejected)
{
    const std::filesystem::path test_root = "test_data/disk/content_store_smoke_duplicate";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::ContentRecord record_1 =
        MakeContentRecord(500, "tenant_1", "dup_object_1", "Original record", 1, 100);

    const core::ContentRecord record_2 =
        MakeContentRecord(500, "tenant_1", "dup_object_2", "Duplicate content id", 1, 200);

    {
        storage::AppendOnlyFileContentStore store("tenant_1", config);

        const core::Status append_status_1 = store.AppendContentRecord(record_1);
        ASSERT_TRUE(append_status_1.IsOk());

        const core::Status append_status_2 = store.AppendContentRecord(record_2);
        ASSERT_FALSE(append_status_2.IsOk());
    }

    RemoveDirectoryIfExists(test_root);
}