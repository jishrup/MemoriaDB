#include "storage/memory/append_only_in_memory_relationship_store.hpp"

namespace memoriadb
{
namespace storage
{
namespace
{

/**
 * @brief Returns true if the relationship record is structurally valid.
 *
 * Phase 1 keeps relationship validation local to the store because the core
 * validation layer currently focuses on content and embedding records.
 *
 * @param relationship Relationship record to validate.
 * @return true If valid
 * @return false Otherwise
 */
bool IsValidRelationship(const core::Relationship& relationship)
{
    // Relationship endpoints must both be present.
    if (relationship.source_content_id == 0 || relationship.target_content_id == 0)
    {
        return false;
    }

    // Relationship type must be explicit.
    if (relationship.relationship_type.empty())
    {
        return false;
    }

    return true;
}

}  // namespace

/**
 * @brief Constructs an empty append only in memory relationship store.
 */
AppendOnlyInMemoryRelationshipStore::AppendOnlyInMemoryRelationshipStore() : mutex_(),
                                                                             records_(),
                                                                             source_to_indices_(),
                                                                             target_to_indices_()
{
}

/**
 * @brief Appends a new relationship record.
 *
 * @param relationship Relationship record to append.
 * @return core::Status Append operation status.
 */
core::Status AppendOnlyInMemoryRelationshipStore::AppendRelationship(const core::Relationship& relationship)
{
    // Validate the relationship before insertion.
    if (!IsValidRelationship(relationship))
    {
        return core::Status(core::StatusCode::InvalidArgument, "Relationship is invalid.");
    }

    std::lock_guard<std::mutex> lock(mutex_);

    // Append to the append only vector.
    records_.push_back(relationship);

    const std::size_t record_index = records_.size() - 1;

    // Index by source for forward graph lookup.
    source_to_indices_[relationship.source_content_id].push_back(record_index);

    // Index by target for reverse graph lookup.
    target_to_indices_[relationship.target_content_id].push_back(record_index);

    // Append successful.
    return core::Status::Ok();
}

/**
 * @brief Fetches relationships by source content identifier.
 *
 * @param source_content_id Source content identifier.
 * @return GetRelationshipsResult Result containing status and relationship list.
 */
GetRelationshipsResult AppendOnlyInMemoryRelationshipStore::GetRelationshipsBySourceContentId(core::ContentId source_content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    GetRelationshipsResult result;
    result.status = core::Status::Ok();

    const auto iterator = source_to_indices_.find(source_content_id);

    // Return not found if there are no outgoing relationships.
    if (iterator == source_to_indices_.end())
    {
        result.status = core::Status(core::StatusCode::NotFound, "No Relationships found for the given source_content_id.");
        return result;
    }

    // Copy relationships in append order.
    for (const std::size_t record_index : iterator->second)
    {
        result.relationships.push_back(records_[record_index]);
    }

    return result;
}

/**
 * @brief Fetches relationships by target content identifier.
 *
 * @param target_content_id Target content identifier.
 * @return GetRelationshipsResult Result containing status and relationship list.
 */
GetRelationshipsResult AppendOnlyInMemoryRelationshipStore::GetRelationshipsByTargetContentId(core::ContentId target_content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    GetRelationshipsResult result;
    result.status = core::Status::Ok();

    const auto iterator = target_to_indices_.find(target_content_id);

    // Return not found if there are no incoming relationships.
    if (iterator == target_to_indices_.end())
    {
        result.status = core::Status(core::StatusCode::NotFound, "No Relationships found for the given target_content_id.");
        return result;
    }

    // Copy relationships in append order.
    for (const std::size_t record_index : iterator->second)
    {
        result.relationships.push_back(records_[record_index]);
    }

    return result;
}

/**
* @brief Flushes pending writes.
*
* In-memory stores have no disk buffer, so this is a no-op.
*
* @return core::Status Always OK.
*/
core::Status AppendOnlyInMemoryRelationshipStore::Flush()
{
    return core::Status::Ok();
}

}  // namespace storage
}  // namespace memoriadb