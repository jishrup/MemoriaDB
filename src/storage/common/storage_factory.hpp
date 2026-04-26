#pragma once

#include <memory>

#include "storage/common/storage_mode.hpp"
#include "storage/common/content_store.hpp"
#include "storage/common/embedding_store.hpp"
#include "storage/common/relationship_store.hpp"
#include "storage/disk/file_store_config.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Factory responsible for creating storage backend implementations.
 *
 * This abstracts away concrete implementations from the rest of the system.
 *
 * Phase 1:
 * - InMemory implementations
 *
 * Phase 1.5:
 * - File-backed append-only implementations
 *
 * This allows the query engine and higher layers to depend only on interfaces.
 */
class StorageFactory
{
public:
    /**
     * @brief Creates a ContentStore implementation.
     *
     * @param mode Storage backend mode.
     * @param tenant_id Tenant identifier.
     * @param config File store configuration (used for file-backed mode).
     * @return std::unique_ptr<ContentStore>
     */
    static std::unique_ptr<ContentStore> CreateContentStore(StorageMode mode,
                                                            const core::TenantId& tenant_id,
                                                            const FileStoreConfig& config);

    /**
     * @brief Creates an EmbeddingStore implementation.
     *
     * @param mode Storage backend mode.
     * @param tenant_id Tenant identifier.
     * @param config File store configuration.
     * @return std::unique_ptr<EmbeddingStore>
     */
    static std::unique_ptr<EmbeddingStore> CreateEmbeddingStore(StorageMode mode,
                                                                const core::TenantId& tenant_id,
                                                                const FileStoreConfig& config);

    /**
     * @brief Creates a RelationshipStore implementation.
     *
     * @param mode Storage backend mode.
     * @param tenant_id Tenant identifier.
     * @param config File store configuration.
     * @return std::unique_ptr<RelationshipStore>
     */
    static std::unique_ptr<RelationshipStore> CreateRelationshipStore(StorageMode mode,
                                                                      const core::TenantId& tenant_id,
                                                                      const FileStoreConfig& config);
};

}  // namespace storage
}  // namespace memoriadb