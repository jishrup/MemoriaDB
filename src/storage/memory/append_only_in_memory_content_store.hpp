#pragma once

#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/content_record.hpp"
#include "storage/common/content_store.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Append only in memory implementation of ContentStore for Phase 1.
 *
 * This implementation is intentionally simple:
 * - records are appended to an in memory vector
 * - lookups are accelerated with in memory indexes
 * - existing records are never modified in place
 *
 * This gives MemoriaDB a clean Phase 1 baseline while preserving the
 * append only semantics required by the locked design.
 */
class AppendOnlyInMemoryContentStore : public ContentStore
{
public:
    /**
     * @brief Constructs an empty append only in memory content store.
     */
    AppendOnlyInMemoryContentStore();

    /**
     * @brief Appends a new content record.
     *
     * The record is validated before insertion. If valid, it is appended
     * to the internal storage vector and the in memory indexes are updated.
     *
     * @param record Content record to append.
     * @return core::Status Append operation status.
     */
    core::Status AppendContentRecord(const core::ContentRecord& record) override;

    /**
     * @brief Fetches a content record by content identifier.
     *
     * @param content_id Content identifier.
     * @return GetContentRecordResult Result containing status and optional record.
     */
    GetContentRecordResult GetContentRecordById(core::ContentId content_id) const override;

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
    GetContentRecordResult GetLatestContentRecordByExternalObjectId(const core::TenantId& tenant_id,
                                                                    const core::AppId& app_id,
                                                                    const core::AgentId& agent_id,
                                                                    const core::UserId& user_id,
                                                                    const core::SessionId& session_id,
                                                                    const core::ExternalObjectId& external_object_id) const override;

    /**
    * @brief Flushes pending writes.
    *
    * In-memory stores have no disk buffer, so this is a no-op.
    *
    * @return core::Status Always OK.
    */
    core::Status Flush() override;

private:
    /**
     * @brief Builds a scoped lookup key for an external object identifier.
     *
     * The external object id alone is not enough because MemoriaDB is
     * multi tenant and multi scope. This helper combines isolation fields
     * with the external identity to keep lookups correct.
     *
     * @param tenant_id Tenant identifier.
     * @param app_id Application identifier.
     * @param agent_id Agent identifier.
     * @param user_id User identifier.
     * @param session_id Session identifier.
     * @param external_object_id Client supplied stable identity.
     * @return std::string Scoped lookup key.
     */
    static std::string MakeScopedExternalKey(const core::TenantId& tenant_id,
                                             const core::AppId& app_id,
                                             const core::AgentId& agent_id,
                                             const core::UserId& user_id,
                                             const core::SessionId& session_id,
                                             const core::ExternalObjectId& external_object_id);

    mutable std::mutex mutex_;                                                               // Protects append and lookup indexes.
    std::vector<core::ContentRecord> records_;                                               // Append only record storage.
    std::unordered_map<core::ContentId, std::size_t> id_to_index_;                           // Maps content id to record index.
    std::unordered_map<std::string, core::ContentId> latest_external_object_to_content_id_;  // Maps scoped external key to latest content id.
};

}  // namespace storage
}  // namespace memoriadb