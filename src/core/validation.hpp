#pragma once

#include "core/content_record.hpp"
#include "core/embedding_record.hpp"
#include "core/status.hpp"

namespace memoriadb
{
namespace core
{

/**
 * @brief Utility class for validating Phase 1 core MemoriaDB contracts.
 *
 * Validation is intentionally centralized so that:
 * - write path rejects malformed records early
 * - storage code can assume basic invariants hold
 *
 * Phase 1 validation focuses on structural correctness for core record types.
 */
class Validation
{
public:
    /**
     * @brief Validates a ContentRecord before insertion.
     *
     * Checks basic record integrity such as identifiers, isolation scope,
     * modality presence, and whether content payload information exists.
     *
     * @param record Content record to validate.
     * @return Status Validation status.
     */
    static Status ValidateContentRecord(const ContentRecord& record);

    /**
     * @brief Validates an EmbeddingRecord before insertion.
     *
     * Checks embedding identifier, linked content identifier, embedding space,
     * dimension, vector payload, and metric related structural constraints.
     *
     * @param record Embedding record to validate.
     * @return Status Validation status.
     */
    static Status ValidateEmbeddingRecord(const EmbeddingRecord& record);

private:
    /**
     * @brief Validates common isolation scope fields.
     *
     * @param tenant_id Tenant identifier.
     * @param app_id Application identifier.
     * @param agent_id Agent identifier.
     * @param user_id User identifier.
     * @param session_id Session identifier.
     * @return Status Validation status.
     */
    static Status ValidateIsolationScope(const TenantId& tenant_id,
                                         const AppId& app_id,
                                         const AgentId& agent_id,
                                         const UserId& user_id,
                                         const SessionId& session_id);
};

}  // namespace core
}  // namespace memoriadb