#pragma once

#include <cstddef>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "core/relationship.hpp"
#include "storage/common/relationship_store.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Append only in memory implementation of RelationshipStore for Phase 1.
 *
 * This implementation stores relationships in append order and maintains
 * source and target indexes for directional lookup.
 */
class AppendOnlyInMemoryRelationshipStore : public RelationshipStore
{
public:
    /**
     * @brief Constructs an empty append only in memory relationship store.
     */
    AppendOnlyInMemoryRelationshipStore();

    /**
     * @brief Appends a new relationship record.
     *
     * @param relationship Relationship record to append.
     * @return core::Status Append operation status.
     */
    core::Status AppendRelationship(const core::Relationship& relationship) override;

    /**
     * @brief Fetches relationships by source content identifier.
     *
     * @param source_content_id Source content identifier.
     * @return GetRelationshipsResult Result containing status and relationship list.
     */
    GetRelationshipsResult GetRelationshipsBySourceContentId(core::ContentId source_content_id) const override;

    /**
     * @brief Fetches relationships by target content identifier.
     *
     * @param target_content_id Target content identifier.
     * @return GetRelationshipsResult Result containing status and relationship list.
     */
    GetRelationshipsResult GetRelationshipsByTargetContentId(core::ContentId target_content_id) const override;

    /**
    * @brief Flushes pending writes.
    *
    * In-memory stores have no disk buffer, so this is a no-op.
    *
    * @return core::Status Always OK.
    */
    core::Status Flush() override;

private:
    mutable std::mutex mutex_;                                                         // Protects append and lookup indexes.
    std::vector<core::Relationship> records_;                                          // Append only relationship storage.
    std::unordered_map<core::ContentId, std::vector<std::size_t>> source_to_indices_;  // Maps source content id to relationship indices.
    std::unordered_map<core::ContentId, std::vector<std::size_t>> target_to_indices_;  // Maps target content id to relationship indices.
};

}  // namespace storage
}  // namespace memoriadb