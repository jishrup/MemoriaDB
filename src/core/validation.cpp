#include "core/validation.hpp"

#include <optional>
#include <string>

namespace memoriadb
{
namespace core
{
namespace
{

/**
 * @brief Returns true if the given string is empty.
 *
 * @param value Input string
 * @return true If empty
 * @return false Otherwise
 */
bool IsEmpty(const std::string& value)
{
    return value.empty();
}

/**
 * @brief Returns true if optional string is missing or empty.
 *
 * @param value Optional string
 * @return true If missing or empty
 * @return false Otherwise
 */
bool IsMissingOrEmpty(const std::optional<std::string>& value)
{
    return !value.has_value() || value->empty();
}

}  // namespace

/**
 * @brief Validates ContentRecord before insertion.
 *
 * Ensures:
 * - content_id is valid
 * - isolation scope is valid
 * - raw_text or blob_ref exists
 * - version and validity constraints are respected
 *
 * @param record Content record
 * @return Status Validation result
 */
Status Validation::ValidateContentRecord(const ContentRecord& record)
{
    // content_id must be assigned before inserting into storage
    // returning early prevents invalid records from entering the system
    if (record.content_id == 0)
    {
        return Status(StatusCode::InvalidArgument, "ContentRecord.content_id must be non-zero.");
    }

    // validate tenant app agent user session isolation
    // this ensures multi-tenant correctness and prevents cross-tenant leakage
    Status isolation_status = ValidateIsolationScope(record.tenant_id,
                                                     record.app_id,
                                                     record.agent_id,
                                                     record.user_id,
                                                     record.session_id);

    // if isolation fails return immediately
    if (!isolation_status.IsOk())
    {
        return isolation_status;
    }

    // content must have either inline text or blob reference
    // without either record has no retrievable content
    if (IsMissingOrEmpty(record.raw_text) && IsMissingOrEmpty(record.blob_ref))
    {
        return Status(StatusCode::InvalidArgument, "ContentRecord must contain either raw_text or blob_ref.");
    }

    // validate temporal consistency
    // valid_from cannot be greater than valid_to
    if (record.valid_from.has_value() &&
        record.valid_to.has_value() &&
        record.valid_from.value() > record.valid_to.value())
    {
        return Status(StatusCode::InvalidArgument, "ContentRecord.valid_from cannot be greater than valid_to.");
    }

    // version numbers start from 1
    // version 0 indicates invalid or uninitialized record
    if (record.version_number == 0)
    {
        return Status(StatusCode::InvalidArgument, "ContentRecord.version_number must be greater than zero.");
    }

    // record cannot supersede itself
    // this would create an invalid version graph
    if (record.supersedes_content_id.has_value() &&
        record.supersedes_content_id.value() == record.content_id)
    {
        return Status(StatusCode::InvalidArgument, "ContentRecord cannot supersede itself.");
    }

    // validation successful
    return Status::Ok();
}

/**
 * @brief Validates EmbeddingRecord before insertion.
 *
 * Ensures:
 * - embedding_id valid
 * - content_id valid
 * - embedding_space_id present
 * - embedding_model present
 * - vector valid
 * - dimension matches vector size
 *
 * @param record Embedding record
 * @return Status Validation result
 */
Status Validation::ValidateEmbeddingRecord(const EmbeddingRecord& record)
{
    // embedding_id must be assigned before storage
    // prevents missing or invalid embedding identity
    if (record.embedding_id == 0)
    {
        return Status(StatusCode::InvalidArgument, "EmbeddingRecord.embedding_id must be non-zero.");
    }

    // embedding must reference a valid content object
    // embeddings without content are meaningless
    if (record.content_id == 0)
    {
        return Status(StatusCode::InvalidArgument, "EmbeddingRecord.content_id must be non-zero.");
    }

    // embedding space defines compatibility group
    // missing space leads to unsafe comparisons
    if (IsEmpty(record.embedding_space_id))
    {
        return Status(StatusCode::InvalidArgument, "EmbeddingRecord.embedding_space_id must not be empty.");
    }

    // embedding model identifier required for debugging and lineage
    if (IsEmpty(record.embedding_model))
    {
        return Status(StatusCode::InvalidArgument, "EmbeddingRecord.embedding_model must not be empty.");
    }

    // vector must not be empty
    // empty vectors break similarity search
    if (record.vector.empty())
    {
        return Status(StatusCode::InvalidArgument, "EmbeddingRecord.vector must not be empty.");
    }

    // dimension must be valid
    if (record.dimension == 0)
    {
        return Status(StatusCode::InvalidArgument, "EmbeddingRecord.dimension must be greater than zero.");
    }

    // dimension must match actual vector size
    // prevents runtime errors during vector comparisons
    if (record.dimension != record.vector.size())
    {
        return Status(StatusCode::InvalidArgument, "EmbeddingRecord.dimension must match vector.size().");
    }

    // validation successful
    return Status::Ok();
}

/**
 * @brief Validates isolation scope.
 *
 * Ensures tenant, app, agent, user, and session IDs are present.
 *
 * @param tenant_id Tenant identifier
 * @param app_id Application identifier
 * @param agent_id Agent identifier
 * @param user_id User identifier
 * @param session_id Session identifier
 * @return Status Validation result
 */
Status Validation::ValidateIsolationScope(const TenantId& tenant_id,
                                          const AppId& app_id,
                                          const AgentId& agent_id,
                                          const UserId& user_id,
                                          const SessionId& session_id)
{
    // tenant_id is mandatory for multi-tenant isolation
    if (IsEmpty(tenant_id))
    {
        return Status(StatusCode::InvalidArgument, "tenant_id must not be empty.");
    }

    // app_id distinguishes applications within tenant
    if (IsEmpty(app_id))
    {
        return Status(StatusCode::InvalidArgument, "app_id must not be empty.");
    }

    // agent_id distinguishes agents within application
    if (IsEmpty(agent_id))
    {
        return Status(StatusCode::InvalidArgument, "agent_id must not be empty.");
    }

    // user_id distinguishes end users
    if (IsEmpty(user_id))
    {
        return Status(StatusCode::InvalidArgument, "user_id must not be empty.");
    }

    // session_id distinguishes conversation or session scope
    if (IsEmpty(session_id))
    {
        return Status(StatusCode::InvalidArgument, "session_id must not be empty.");
    }

    // isolation validated successfully
    return Status::Ok();
}

}  // namespace core
}  // namespace memoriadb