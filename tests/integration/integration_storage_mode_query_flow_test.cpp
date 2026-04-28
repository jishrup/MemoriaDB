#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "api/id_generator.hpp"
#include "api/memory_writer.hpp"
#include "api/query_engine.hpp"
#include "core/content_record.hpp"
#include "core/embedding_record.hpp"
#include "query/query_engine_impl.hpp"
#include "query/query_request.hpp"
#include "storage/common/storage_factory.hpp"
#include "storage/common/storage_mode.hpp"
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
 * @brief Builds a file store configuration for integration testing.
 *
 * @param root_data_directory Root directory used by file-backed storage.
 * @return storage::FileStoreConfig File store configuration.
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
 * @brief Builds a valid content record without assigning content_id.
 *
 * MemoryWriter is expected to assign content_id through AtomicIdGenerator.
 *
 * @param tenant_id Tenant identifier.
 * @param external_object_id External object identifier.
 * @param raw_text Text content.
 * @return core::ContentRecord Content record.
 */
static core::ContentRecord MakeContentRecord(const core::TenantId& tenant_id,
                                             const core::ExternalObjectId& external_object_id,
                                             const std::string& raw_text)
{
    core::ContentRecord record;
    record.content_id = 0;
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
        {"test_type", "storage_mode_query_flow"}
    };
    record.provenance =
    {
        {"source", "integration_test"}
    };
    record.created_at = 100;
    record.updated_at = 100;
    record.valid_from = std::nullopt;
    record.valid_to = std::nullopt;
    record.version_number = 1;
    record.supersedes_content_id = std::nullopt;
    record.importance_score = 0.75F;
    record.importance_source = "client";
    record.pinned = false;
    record.access_count = 0;
    record.last_accessed_at = 0;

    return record;
}

/**
 * @brief Builds a valid embedding record without assigning embedding_id.
 *
 * MemoryWriter is expected to assign embedding_id through AtomicIdGenerator.
 *
 * @param content_id Linked content identifier.
 * @param vector Embedding vector.
 * @return core::EmbeddingRecord Embedding record.
 */
static core::EmbeddingRecord MakeEmbeddingRecord(core::ContentId content_id,
                                                 const std::vector<float>& vector)
{
    core::EmbeddingRecord record;
    record.embedding_id = 0;
    record.content_id = content_id;
    record.embedding_space_id = "text_space";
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
 * @brief Builds a query request matching the test embedding space.
 *
 * @param tenant_id Tenant identifier.
 * @param query_vector Query vector.
 * @param top_k Number of results requested.
 * @return query::QueryRequest Query request.
 */
static query::QueryRequest MakeQueryRequest(const core::TenantId& tenant_id,
                                            const std::vector<float>& query_vector,
                                            std::uint32_t top_k)
{
    query::QueryRequest request;
    request.tenant_id = tenant_id;
    request.app_id = "app_1";
    request.agent_id = "agent_1";
    request.user_id = "user_1";
    request.session_id = "session_1";
    request.query_vector = query_vector;
    request.embedding_space_id = "text_space";
    request.dimension = static_cast<std::uint32_t>(query_vector.size());
    request.distance_metric = core::DistanceMetric::Cosine;
    request.top_k = top_k;

    return request;
}

/**
 * @brief Runs the complete write-and-search flow without restart.
 *
 * This validates that a storage backend can accept writes through MemoryWriter
 * and immediately serve QueryEngineImpl search results.
 *
 * @param mode Storage backend mode.
 * @param root_data_directory File-backed root directory.
 */
static void RunWriteAndSearchFlow(storage::StorageMode mode,
                                  const std::filesystem::path& root_data_directory)
{
    const core::TenantId tenant_id = "tenant_1";
    const storage::FileStoreConfig config = MakeFileStoreConfig(root_data_directory);

    auto content_store = storage::StorageFactory::CreateContentStore(mode, tenant_id, config);

    auto embedding_store = storage::StorageFactory::CreateEmbeddingStore(mode, tenant_id, config);

    auto relationship_store = storage::StorageFactory::CreateRelationshipStore(mode, tenant_id, config);

    ASSERT_TRUE(content_store);
    ASSERT_TRUE(embedding_store);
    ASSERT_TRUE(relationship_store);

    api::AtomicIdGenerator id_generator;

    api::MemoryWriter writer(*content_store,
                             *embedding_store,
                             *relationship_store,
                             id_generator);

    core::ContentRecord content_1 = MakeContentRecord(tenant_id,
                                                      "external_content_1",
                                                      "MemoriaDB stores AI memory");

    core::ContentRecord content_2 = MakeContentRecord(tenant_id,
                                                      "external_content_2",
                                                      "Unrelated content should rank lower");

    ASSERT_TRUE(writer.AppendContentRecord(content_1).IsOk());
    ASSERT_TRUE(writer.AppendContentRecord(content_2).IsOk());

    ASSERT_NE(content_1.content_id, 0);
    ASSERT_NE(content_2.content_id, 0);

    core::EmbeddingRecord embedding_1 = MakeEmbeddingRecord(content_1.content_id, {1.0F, 0.0F, 0.0F});

    core::EmbeddingRecord embedding_2 = MakeEmbeddingRecord(content_2.content_id, {0.0F, 1.0F, 0.0F});

    ASSERT_TRUE(writer.AppendEmbeddingRecord(embedding_1).IsOk());
    ASSERT_TRUE(writer.AppendEmbeddingRecord(embedding_2).IsOk());

    query::QueryEngineImpl query_engine(*content_store, *embedding_store);

    const query::QueryRequest request = MakeQueryRequest(tenant_id, {1.0F, 0.0F, 0.0F}, 1);

    const api::SearchResult result = query_engine.Search(request);

    ASSERT_TRUE(result.status.IsOk());
    ASSERT_EQ(result.response.results.size(), 1);

    EXPECT_EQ(result.response.results[0].content_id, content_1.content_id);
    EXPECT_EQ(result.response.results[0].snippet, "MemoriaDB stores AI memory");
    EXPECT_EQ(result.response.results[0].metadata.at("project"), "memoriadb");
}

/**
 * @brief Runs the complete file-backed write, restart, and search flow.
 *
 * This validates the full Phase 1.5 user-facing behavior:
 * write data, drop in-memory runtime state, reload from disk, and search.
 *
 * @param root_data_directory File-backed root directory.
 */
static void RunFileBackedRestartAndSearchFlow(const std::filesystem::path& root_data_directory)
{
    const core::TenantId tenant_id = "tenant_1";
    const storage::FileStoreConfig config = MakeFileStoreConfig(root_data_directory);

    core::ContentId expected_content_id = 0;

    {
        auto content_store = storage::StorageFactory::CreateContentStore(storage::StorageMode::FileBacked,
                                                                         tenant_id,
                                                                         config);

        auto embedding_store = storage::StorageFactory::CreateEmbeddingStore(storage::StorageMode::FileBacked,
                                                                             tenant_id,
                                                                             config);

        auto relationship_store = storage::StorageFactory::CreateRelationshipStore(storage::StorageMode::FileBacked,
                                                                                   tenant_id,
                                                                                   config);

        ASSERT_TRUE(content_store);
        ASSERT_TRUE(embedding_store);
        ASSERT_TRUE(relationship_store);

        api::AtomicIdGenerator id_generator;

        api::MemoryWriter writer(*content_store,
                                 *embedding_store,
                                 *relationship_store,
                                 id_generator);

        core::ContentRecord content = MakeContentRecord(tenant_id,
                                                        "external_restart_content",
                                                        "Persistent memory survives restart");

        ASSERT_TRUE(writer.AppendContentRecord(content).IsOk());
        ASSERT_NE(content.content_id, 0);

        expected_content_id = content.content_id;

        core::EmbeddingRecord embedding = MakeEmbeddingRecord(content.content_id, {1.0F, 0.0F, 0.0F});

        ASSERT_TRUE(writer.AppendEmbeddingRecord(embedding).IsOk());
    }

    {
        auto reloaded_content_store = storage::StorageFactory::CreateContentStore(storage::StorageMode::FileBacked,
                                                                                  tenant_id,
                                                                                  config);

        auto reloaded_embedding_store = storage::StorageFactory::CreateEmbeddingStore(storage::StorageMode::FileBacked,
                                                                                      tenant_id,
                                                                                      config);

        ASSERT_TRUE(reloaded_content_store);
        ASSERT_TRUE(reloaded_embedding_store);

        query::QueryEngineImpl query_engine(*reloaded_content_store,
                                            *reloaded_embedding_store);

        const query::QueryRequest request = MakeQueryRequest(tenant_id, {1.0F, 0.0F, 0.0F}, 1);

        const api::SearchResult result = query_engine.Search(request);

        ASSERT_TRUE(result.status.IsOk());
        ASSERT_EQ(result.response.results.size(), 1);

        EXPECT_EQ(result.response.results[0].content_id, expected_content_id);
        EXPECT_EQ(result.response.results[0].snippet, "Persistent memory survives restart");
    }
}

TEST(StorageModeQueryFlowIntegrationTest, InMemoryWriteAndSearchReturnsResults)
{
    RunWriteAndSearchFlow(storage::StorageMode::InMemory, "test_data/integration/in_memory_unused");
}

TEST(StorageModeQueryFlowIntegrationTest, FileBackedWriteAndSearchReturnsResults)
{
    const std::filesystem::path test_root = "test_data/integration/file_backed_write_search";

    RemoveDirectoryIfExists(test_root);

    RunWriteAndSearchFlow(storage::StorageMode::FileBacked, test_root);

    RemoveDirectoryIfExists(test_root);
}

TEST(StorageModeQueryFlowIntegrationTest, FileBackedWriteRestartAndSearchReturnsResults)
{
    const std::filesystem::path test_root = "test_data/integration/file_backed_restart_search";

    RemoveDirectoryIfExists(test_root);

    RunFileBackedRestartAndSearchFlow(test_root);

    RemoveDirectoryIfExists(test_root);
}