#include "storage/common/storage_factory.hpp"

#include "storage/memory/append_only_in_memory_content_store.hpp"
#include "storage/memory/append_only_in_memory_embedding_store.hpp"
#include "storage/memory/append_only_in_memory_relationship_store.hpp"

#include "storage/disk/append_only_file_content_store.hpp"
#include "storage/disk/append_only_file_embedding_store.hpp"
#include "storage/disk/append_only_file_relationship_store.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Creates a ContentStore implementation based on storage mode.
 *
 * This method centralizes backend selection logic and ensures that
 * higher layers depend only on the ContentStore interface.
 *
 * @param mode Storage backend mode.
 * @param tenant_id Tenant identifier (used for file-backed storage).
 * @param config File store configuration.
 * @return std::unique_ptr<ContentStore> Concrete implementation.
 */
std::unique_ptr<ContentStore> StorageFactory::CreateContentStore(StorageMode mode,
                                                                 const core::TenantId& tenant_id,
                                                                 const FileStoreConfig& config)
{
    if (mode == StorageMode::InMemory)
    {
        return std::make_unique<AppendOnlyInMemoryContentStore>();
    }
    else if (mode == StorageMode::FileBacked)
    {
        return std::make_unique<AppendOnlyFileContentStore>(tenant_id, config);
    }

    return nullptr;
}

/**
 * @brief Creates an EmbeddingStore implementation based on storage mode.
 *
 * @param mode Storage backend mode.
 * @param tenant_id Tenant identifier.
 * @param config File store configuration.
 * @return std::unique_ptr<EmbeddingStore> Concrete implementation.
 */
std::unique_ptr<EmbeddingStore> StorageFactory::CreateEmbeddingStore(StorageMode mode,
                                                                     const core::TenantId& tenant_id,
                                                                     const FileStoreConfig& config)
{
    if (mode == StorageMode::InMemory)
    {
        return std::make_unique<AppendOnlyInMemoryEmbeddingStore>();
    }
    else if (mode == StorageMode::FileBacked)
    {
        return std::make_unique<AppendOnlyFileEmbeddingStore>(tenant_id, config);
    }

    return nullptr;
}

/**
 * @brief Creates a RelationshipStore implementation based on storage mode.
 *
 * @param mode Storage backend mode.
 * @param tenant_id Tenant identifier.
 * @param config File store configuration.
 * @return std::unique_ptr<RelationshipStore> Concrete implementation.
 */
std::unique_ptr<RelationshipStore> StorageFactory::CreateRelationshipStore(StorageMode mode,
                                                                           const core::TenantId& tenant_id,
                                                                           const FileStoreConfig& config)
{
    if (mode == StorageMode::InMemory)
    {
        return std::make_unique<AppendOnlyInMemoryRelationshipStore>();
    }
    else if (mode == StorageMode::FileBacked)
    {
        return std::make_unique<AppendOnlyFileRelationshipStore>(tenant_id, config);
    }

    return nullptr;
}

}  // namespace storage
}  // namespace memoriadb