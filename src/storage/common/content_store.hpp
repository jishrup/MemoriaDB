#pragma once

#include <optional>

#include "core/content_record.hpp"
#include "core/status.hpp"
#include "core/types.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Result wrapper for fetching a single content record.
 *
 * This keeps the interface explicit by returning both operation status
 * and an optional payload.
 */
struct GetContentRecordResult
{
    core::Status status;                           // Operation status.
    std::optional<core::ContentRecord> record;     // Returned content record if found.
};

/**
 * @brief Abstract append only content storage contract for Phase 1.
 *
 * ContentStore is responsible for storing and retrieving logical content objects.
 * Physical storage details are intentionally hidden behind this interface.
 *
 * Phase 1 expectations:
 * - append only content insertion
 * - lookup by content identifier
 * - optional lookup of latest version by external object identifier
 */
class ContentStore
{
public:
    /**
     * @brief Virtual destructor for interface type.
     */
    virtual ~ContentStore() = default;

    /**
     * @brief Appends a new content record.
     *
     * Phase 1 content writes are append only. New versions should be inserted
     * as new records rather than mutating old records in place.
     *
     * @param record Content record to append.
     * @return core::Status Append operation status.
     */
    virtual core::Status AppendContentRecord(const core::ContentRecord& record) = 0;

    /**
     * @brief Fetches a content record by content identifier.
     *
     * @param content_id Content identifier.
     * @return GetContentRecordResult Result containing status and optional record.
     */
    virtual GetContentRecordResult GetContentRecordById(core::ContentId content_id) const = 0;

    /**
     * @brief Fetches the latest content record for a given external object identifier.
     *
     * This is useful for version aware lookups where the client uses a stable
     * external identity and MemoriaDB stores append only versions internally.
     *
     * @param tenant_id Tenant identifier.
     * @param app_id Application identifier.
     * @param agent_id Agent identifier.
     * @param user_id User identifier.
     * @param session_id Session identifier.
     * @param external_object_id Client supplied stable identity.
     * @return GetContentRecordResult Result containing status and optional latest record.
     */
    virtual GetContentRecordResult GetLatestContentRecordByExternalObjectId(const core::TenantId& tenant_id,
                                                                            const core::AppId& app_id,
                                                                            const core::AgentId& agent_id,
                                                                            const core::UserId& user_id,
                                                                            const core::SessionId& session_id,
                                                                            const core::ExternalObjectId& external_object_id) const = 0;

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