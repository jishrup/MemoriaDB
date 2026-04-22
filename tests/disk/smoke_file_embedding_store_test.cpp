#include <filesystem>
#include <vector>

#include <gtest/gtest.h>

#include "core/embedding_record.hpp"
#include "storage/disk/append_only_file_embedding_store.hpp"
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
 * @brief Builds a valid EmbeddingRecord for persistence testing.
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
 * @brief Builds a standard FileStoreConfig for disk persistence tests.
 *
 * @param root_data_directory Test root directory.
 * @return storage::FileStoreConfig Config object.
 */
static storage::FileStoreConfig MakeFileStoreConfig(const std::filesystem::path& root_data_directory)
{
    storage::FileStoreConfig config;

    // Use the field name that exists in your current FileStoreConfig.
    config.root_data_directory = root_data_directory;
    config.max_segment_size_bytes = 64ULL * 1024ULL * 1024ULL;
    config.write_buffer_size_bytes = 64ULL * 1024ULL;
    config.flush_on_append = true;
    config.fsync_on_append = false;

    return config;
}

TEST(AppendOnlyFileEmbeddingStoreSmokeTest, PersistAndReloadSingleEmbedding)
{
    const std::filesystem::path test_root = "test_data/disk/embedding_single";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::EmbeddingRecord expected_record = MakeEmbeddingRecord(1, 100, 8);

    {
        storage::AppendOnlyFileEmbeddingStore store("tenant_1", config);

        const core::Status append_status = store.AppendEmbeddingRecord(expected_record);
        ASSERT_TRUE(append_status.IsOk());
    }

    {
        storage::AppendOnlyFileEmbeddingStore reloaded_store("tenant_1", config);

        const storage::GetEmbeddingRecordResult result = reloaded_store.GetEmbeddingRecordById(expected_record.embedding_id);

        ASSERT_TRUE(result.status.IsOk());
        ASSERT_TRUE(result.record.has_value());

        const core::EmbeddingRecord& loaded_record = result.record.value();

        EXPECT_EQ(loaded_record.embedding_id, expected_record.embedding_id);
        EXPECT_EQ(loaded_record.content_id, expected_record.content_id);
        EXPECT_EQ(loaded_record.embedding_space_id, expected_record.embedding_space_id);
        EXPECT_EQ(loaded_record.embedding_model, expected_record.embedding_model);
        EXPECT_EQ(loaded_record.dimension, expected_record.dimension);
        EXPECT_EQ(loaded_record.distance_metric, expected_record.distance_metric);
        EXPECT_EQ(loaded_record.modality_projection, expected_record.modality_projection);
        EXPECT_EQ(loaded_record.source_field, expected_record.source_field);
        EXPECT_EQ(loaded_record.vector, expected_record.vector);
        EXPECT_EQ(loaded_record.created_at, expected_record.created_at);
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileEmbeddingStoreSmokeTest, MultipleEmbeddingsPerContentPersistAcrossRestart)
{
    const std::filesystem::path test_root = "test_data/disk/embedding_multi";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::EmbeddingRecord embedding_1 = MakeEmbeddingRecord(1, 200, 8);
    const core::EmbeddingRecord embedding_2 = MakeEmbeddingRecord(2, 200, 8);
    const core::EmbeddingRecord embedding_3 = MakeEmbeddingRecord(3, 200, 8);

    {
        storage::AppendOnlyFileEmbeddingStore store("tenant_1", config);

        ASSERT_TRUE(store.AppendEmbeddingRecord(embedding_1).IsOk());
        ASSERT_TRUE(store.AppendEmbeddingRecord(embedding_2).IsOk());
        ASSERT_TRUE(store.AppendEmbeddingRecord(embedding_3).IsOk());
    }

    {
        storage::AppendOnlyFileEmbeddingStore reloaded_store("tenant_1", config);

        const storage::GetEmbeddingRecordsResult result = reloaded_store.GetEmbeddingRecordsByContentId(200);

        ASSERT_TRUE(result.status.IsOk());
        EXPECT_EQ(result.records.size(), 3);
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileEmbeddingStoreSmokeTest, MultipleContentGroupingPersistsAcrossRestart)
{
    const std::filesystem::path test_root = "test_data/disk/embedding_grouping";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::EmbeddingRecord embedding_1 = MakeEmbeddingRecord(1, 100, 8);
    const core::EmbeddingRecord embedding_2 = MakeEmbeddingRecord(2, 200, 8);
    const core::EmbeddingRecord embedding_3 = MakeEmbeddingRecord(3, 100, 8);

    {
        storage::AppendOnlyFileEmbeddingStore store("tenant_1", config);

        ASSERT_TRUE(store.AppendEmbeddingRecord(embedding_1).IsOk());
        ASSERT_TRUE(store.AppendEmbeddingRecord(embedding_2).IsOk());
        ASSERT_TRUE(store.AppendEmbeddingRecord(embedding_3).IsOk());
    }

    {
        storage::AppendOnlyFileEmbeddingStore reloaded_store("tenant_1", config);

        const storage::GetEmbeddingRecordsResult result_1 = reloaded_store.GetEmbeddingRecordsByContentId(100);

        const storage::GetEmbeddingRecordsResult result_2 = reloaded_store.GetEmbeddingRecordsByContentId(200);

        ASSERT_TRUE(result_1.status.IsOk());
        ASSERT_TRUE(result_2.status.IsOk());

        EXPECT_EQ(result_1.records.size(), 2);
        EXPECT_EQ(result_2.records.size(), 1);
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileEmbeddingStoreSmokeTest, VectorIntegrityAfterRestart)
{
    const std::filesystem::path test_root = "test_data/disk/embedding_vector_integrity";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    core::EmbeddingRecord expected_record = MakeEmbeddingRecord(1, 100, 5);
    expected_record.vector = {1.0F, 2.0F, 3.0F, 4.0F, 5.0F};

    {
        storage::AppendOnlyFileEmbeddingStore store("tenant_1", config);

        const core::Status append_status = store.AppendEmbeddingRecord(expected_record);
        ASSERT_TRUE(append_status.IsOk());
    }

    {
        storage::AppendOnlyFileEmbeddingStore reloaded_store("tenant_1", config);

        const storage::GetEmbeddingRecordResult result = reloaded_store.GetEmbeddingRecordById(1);

        ASSERT_TRUE(result.status.IsOk());
        ASSERT_TRUE(result.record.has_value());
        EXPECT_EQ(result.record->vector, expected_record.vector);
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileEmbeddingStoreSmokeTest, DuplicateEmbeddingIdRejected)
{
    const std::filesystem::path test_root = "test_data/disk/embedding_duplicate";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::EmbeddingRecord embedding_1 = MakeEmbeddingRecord(1, 100, 8);
    const core::EmbeddingRecord embedding_2 = MakeEmbeddingRecord(1, 200, 8);

    {
        storage::AppendOnlyFileEmbeddingStore store("tenant_1", config);

        const core::Status append_status_1 = store.AppendEmbeddingRecord(embedding_1);
        ASSERT_TRUE(append_status_1.IsOk());

        const core::Status append_status_2 = store.AppendEmbeddingRecord(embedding_2);
        ASSERT_FALSE(append_status_2.IsOk());
    }

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileEmbeddingStoreSmokeTest, SegmentFileCreated)
{
    const std::filesystem::path test_root = "test_data/disk/embedding_file_check";
    RemoveDirectoryIfExists(test_root);

    const storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    const core::EmbeddingRecord embedding = MakeEmbeddingRecord(10, 500, 4);

    {
        storage::AppendOnlyFileEmbeddingStore store("tenant_1", config);

        const core::Status append_status = store.AppendEmbeddingRecord(embedding);
        ASSERT_TRUE(append_status.IsOk());
    }

    const std::filesystem::path expected_segment_path = test_root / "tenant_tenant_1" / "embedding_segment_000001.mem";

    EXPECT_TRUE(std::filesystem::exists(expected_segment_path));

    RemoveDirectoryIfExists(test_root);
}

TEST(AppendOnlyFileEmbeddingStoreSmokeTest, SegmentRolloverCreatesSecondSegment)
{
    const std::filesystem::path test_root = "test_data/disk/embedding_rollover";
    RemoveDirectoryIfExists(test_root);

    storage::FileStoreConfig config = MakeFileStoreConfig(test_root);

    // Override only for this test to force rollover aggressively.
    config.max_segment_size_bytes = 2048;

    {
        storage::AppendOnlyFileEmbeddingStore store("tenant_1", config);

        for (int index = 1; index <= 20; index++)
        {
            const core::EmbeddingRecord embedding = MakeEmbeddingRecord(static_cast<core::EmbeddingId>(index), 100, 128);

            ASSERT_TRUE(store.AppendEmbeddingRecord(embedding).IsOk());
        }
    }

    const std::filesystem::path tenant_directory = test_root / "tenant_tenant_1";

    std::cout << "Tenant directory: " << tenant_directory << std::endl;
    ASSERT_TRUE(std::filesystem::exists(tenant_directory));

    std::cout << "Files present after writes:" << std::endl;
    for (const auto& entry : std::filesystem::directory_iterator(tenant_directory))
    {
        std::cout << "  " << entry.path().filename().string() << std::endl;
    }

    const std::filesystem::path first_segment =  tenant_directory / "embedding_segment_000001.mem";

    const std::filesystem::path second_segment = tenant_directory / "embedding_segment_000002.mem";

    EXPECT_TRUE(std::filesystem::exists(first_segment));
    EXPECT_TRUE(std::filesystem::exists(second_segment));

    {
        storage::AppendOnlyFileEmbeddingStore reloaded_store("tenant_1", config);

        const storage::GetEmbeddingRecordsResult result =
            reloaded_store.GetEmbeddingRecordsByContentId(100);

        std::cout << "Reloaded embedding count: " << result.records.size() << std::endl;

        ASSERT_TRUE(result.status.IsOk());
        EXPECT_EQ(result.records.size(), 20);
    }

    RemoveDirectoryIfExists(test_root);
}