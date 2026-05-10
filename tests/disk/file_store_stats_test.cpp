#include <filesystem>

#include <gtest/gtest.h>

#include "core/content_record.hpp"
#include "storage/disk/append_only_file_content_store.hpp"
#include "storage/disk/file_store_config.hpp"
#include "storage/disk/file_store_stats.hpp"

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
 * @brief Builds file store configuration for stats tests.
 *
 * @param root_data_directory Root directory used by the test.
 * @return memoriadb::storage::FileStoreConfig File store config.
 */
static memoriadb::storage::FileStoreConfig MakeFileStoreConfig(const std::filesystem::path& root_data_directory)
{
    memoriadb::storage::FileStoreConfig config;
    config.root_data_directory = root_data_directory;
    config.max_segment_size_bytes = 64ULL * 1024ULL * 1024ULL;
    config.write_buffer_size_bytes = 1024;
    config.flush_on_append = false;
    config.fsync_on_append = false;

    return config;
}

/**
 * @brief Builds a valid content record for stats testing.
 *
 * @param content_id Content identifier.
 * @return memoriadb::core::ContentRecord Content record.
 */
static memoriadb::core::ContentRecord MakeContentRecord(memoriadb::core::ContentId content_id)
{
    memoriadb::core::ContentRecord record;
    record.content_id = content_id;
    record.tenant_id = "tenant_1";
    record.app_id = "app_1";
    record.agent_id = "agent_1";
    record.user_id = "user_1";
    record.session_id = "session_1";
    record.external_object_id = "external_" + std::to_string(content_id);
    record.modality = memoriadb::core::Modality::Text;
    record.raw_text = "stats test content";
    record.created_at = 100;
    record.updated_at = 100;
    record.version_number = 1;

    return record;
}

TEST(FileStoreStatsTest, ContentStoreExposesWriteBufferStats)
{
    const std::filesystem::path test_root = "test_data/disk/file_store_stats";
    RemoveDirectoryIfExists(test_root);

    const memoriadb::storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    memoriadb::storage::AppendOnlyFileContentStore store("tenant_1", config);

    ASSERT_TRUE(store.AppendContentRecord(MakeContentRecord(1)).IsOk());
    ASSERT_TRUE(store.AppendContentRecord(MakeContentRecord(2)).IsOk());

    const memoriadb::storage::FileStoreStats stats = store.GetStats();

    EXPECT_EQ(stats.write_buffer_stats.append_calls, 2);
    EXPECT_GT(stats.write_buffer_stats.buffered_bytes, 0);
    EXPECT_EQ(stats.write_buffer_stats.direct_write_calls, 0);

    ASSERT_TRUE(store.Flush().IsOk());

    const memoriadb::storage::FileStoreStats stats_after_flush = store.GetStats();

    EXPECT_GE(stats_after_flush.write_buffer_stats.flush_calls, 1);
    EXPECT_GT(stats_after_flush.write_buffer_stats.written_bytes, 0);

    RemoveDirectoryIfExists(test_root);
}