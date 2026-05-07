#pragma once

#include <vector>

#include "core/relationship.hpp"
#include "core/status.hpp"
#include "core/types.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Result wrapper for fetching multiple relationship records.
 */
struct GetRelationshipsResult
{
    core::Status status;                              // Operation status.
    std::vector<core::Relationship> relationships;    // Returned relationship records.
};

/**
 * @brief Abstract append only relationship storage contract for Phase 1.
 *
 * RelationshipStore is responsible for storing and retrieving relationships
 * between content records.
 *
 * Phase 1 expectations:
 * - append only relationship insertion
 * - lookup by source content identifier
 * - lookup by target content identifier
 */
class RelationshipStore
{
public:
    /**
     * @brief Virtual destructor for interface type.
     */
    virtual ~RelationshipStore() = default;

    /**
     * @brief Appends a new relationship record.
     *
     * Relationship writes are append only in Phase 1.
     *
     * @param relationship Relationship record to append.
     * @return core::Status Append operation status.
     */
    virtual core::Status AppendRelationship(const core::Relationship& relationship) = 0;

    /**
     * @brief Fetches relationships by source content identifier.
     *
     * @param source_content_id Source content identifier.
     * @return GetRelationshipsResult Result containing status and relationship list.
     */
    virtual GetRelationshipsResult GetRelationshipsBySourceContentId(core::ContentId source_content_id) const = 0;

    /**
     * @brief Fetches relationships by target content identifier.
     *
     * @param target_content_id Target content identifier.
     * @return GetRelationshipsResult Result containing status and relationship list.
     */
    virtual GetRelationshipsResult GetRelationshipsByTargetContentId(core::ContentId target_content_id) const = 0;

    /**
    * @brief Flushes any buffered writes owned by this store.
    *
    * In-memory stores may implement this as a no-op.
    * File-backed stores flush pending write-buffer data to the active segment.
    *
    * @return core::Status Flush status.
    */
    virtual core::Status Flush() = 0;
};

}  // namespace storage
}  // namespace memoriadb