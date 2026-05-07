#include "storage/memory/append_only_in_memory_content_store.hpp"

#include <utility>

#include "core/validation.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Constructs an empty append only in memory content store.
 */
AppendOnlyInMemoryContentStore::AppendOnlyInMemoryContentStore() : mutex_(),
                                                                   records_(),
                                                                   id_to_index_(),
                                                                   latest_external_object_to_content_id_()
{
}

/**
 * @brief Appends a new content record.
 *
 * The store validates the record before insertion. Records are always appended
 * to preserve append only semantics and version history.
 *
 * @param record Content record to append.
 * @return core::Status Append operation status.
 */
core::Status AppendOnlyInMemoryContentStore::AppendContentRecord(const core::ContentRecord& record)
{
    // Validate record before it enters storage.
    core::Status validation_status = core::Validation::ValidateContentRecord(record);

    // Return immediately if the record is malformed.
    if (!validation_status.IsOk())
    {
        return validation_status;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    // Reject duplicate content ids because the in memory index assumes uniqueness.
    if (id_to_index_.find(record.content_id) != id_to_index_.end())
    {
        return core::Status(core::StatusCode::AlreadyExists, "ContentRecord with the given content_id already exists.");
    }

    // Append the record to the append only vector.
    records_.push_back(record);

    // Record the index for direct id lookup.
    const std::size_t record_index = records_.size() - 1;
    id_to_index_[record.content_id] = record_index;

    // Update latest-version lookup when external identity is present.
    if (!record.external_object_id.empty())
    {
        const std::string scoped_key = MakeScopedExternalKey(record.tenant_id,
                                                             record.app_id,
                                                             record.agent_id,
                                                             record.user_id,
                                                             record.session_id,
                                                             record.external_object_id);

        latest_external_object_to_content_id_[scoped_key] = record.content_id;
    }

    // Append successful.
    return core::Status::Ok();
}

/**
 * @brief Fetches a content record by content identifier.
 *
 * @param content_id Content identifier.
 * @return GetContentRecordResult Result containing status and optional record.
 */
GetContentRecordResult AppendOnlyInMemoryContentStore::GetContentRecordById(core::ContentId content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    // Lookup the content id in the direct index.
    const auto iterator = id_to_index_.find(content_id);

    // Return not found if there is no such id.
    if (iterator == id_to_index_.end())
    {
        return GetContentRecordResult
        {
            core::Status(core::StatusCode::NotFound, "ContentRecord not found."),
            std::nullopt
        };
    }

    // Return a copy of the stored record.
    return GetContentRecordResult
    {
        core::Status::Ok(),
        records_[iterator->second]
    };
}

/**
 * @brief Fetches the latest content record for a scoped external object identifier.
 *
 * @param tenant_id Tenant identifier.
 * @param app_id Application identifier.
 * @param agent_id Agent identifier.
 * @param user_id User identifier.
 * @param session_id Session identifier.
 * @param external_object_id Client supplied stable identity.
 * @return GetContentRecordResult Result containing status and optional latest record.
 */
GetContentRecordResult AppendOnlyInMemoryContentStore::GetLatestContentRecordByExternalObjectId(const core::TenantId& tenant_id,
                                                                                                const core::AppId& app_id,
                                                                                                const core::AgentId& agent_id,
                                                                                                const core::UserId& user_id,
                                                                                                const core::SessionId& session_id,
                                                                                                const core::ExternalObjectId& external_object_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    // Build the scoped key so that lookups remain isolation aware.
    const std::string scoped_key = MakeScopedExternalKey(tenant_id,
                                                         app_id,
                                                         agent_id,
                                                         user_id,
                                                         session_id,
                                                         external_object_id);

    const auto latest_iterator = latest_external_object_to_content_id_.find(scoped_key);

    // Return not found if no latest version exists for this scoped external id.
    if (latest_iterator == latest_external_object_to_content_id_.end())
    {
        return GetContentRecordResult
        {
            core::Status(core::StatusCode::NotFound, "Latest ContentRecord for external_object_id not found."),
            std::nullopt
        };
    }

    const auto id_iterator = id_to_index_.find(latest_iterator->second);

    // This should not normally happen if indexes stay consistent, but checking
    // here protects the store from corrupted lookup state.
    if (id_iterator == id_to_index_.end())
    {
        return GetContentRecordResult
        {
            core::Status(core::StatusCode::InternalError, "Latest content index is inconsistent."),
            std::nullopt
        };
    }

    // Return the latest record for the scoped external object.
    return GetContentRecordResult
    {
        core::Status::Ok(),
        records_[id_iterator->second]
    };
}

/**
* @brief Flushes pending writes.
*
* In-memory stores have no disk buffer, so this is a no-op.
*
* @return core::Status Always OK.
*/
core::Status AppendOnlyInMemoryContentStore::Flush()
{
    return core::Status::Ok();
}

/**
 * @brief Builds a scoped lookup key for an external object identifier.
 *
 * @param tenant_id Tenant identifier.
 * @param app_id Application identifier.
 * @param agent_id Agent identifier.
 * @param user_id User identifier.
 * @param session_id Session identifier.
 * @param external_object_id Client supplied stable identity.
 * @return std::string Scoped lookup key.
 */
std::string AppendOnlyInMemoryContentStore::MakeScopedExternalKey(const core::TenantId& tenant_id,
                                                                  const core::AppId& app_id,
                                                                  const core::AgentId& agent_id,
                                                                  const core::UserId& user_id,
                                                                  const core::SessionId& session_id,
                                                                  const core::ExternalObjectId& external_object_id)
{
    // Use a stable delimiter based key for Phase 1.
    // This is simple, readable, and sufficient for in memory indexing.
    return tenant_id + "|" +
           app_id + "|" +
           agent_id + "|" +
           user_id + "|" +
           session_id + "|" +
           external_object_id;
}

}  // namespace storage
}  // namespace memoriadb