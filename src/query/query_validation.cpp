#include "query/query_validation.hpp"

#include <string>

namespace memoriadb
{
namespace query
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

}  // namespace

/**
 * @brief Validates a QueryRequest before execution.
 *
 * Ensures:
 * - query_vector exists
 * - embedding_space_id exists
 * - dimension matches vector size
 * - top_k valid
 * - isolation scope valid
 *
 * @param request Query request
 * @return core::Status Validation result
 */
core::Status QueryValidation::ValidateQueryRequest(const QueryRequest& request)
{
    // query vector must exist
    // without vector we cannot perform similarity search
    if (request.query_vector.empty())
    {
        return core::Status(core::StatusCode::InvalidArgument, "QueryRequest.query_vector must not be empty.");
    }

    // embedding space required to restrict search domain
    if (IsEmpty(request.embedding_space_id))
    {
        return core::Status(core::StatusCode::InvalidArgument, "QueryRequest.embedding_space_id must not be empty.");
    }

    // dimension must be valid
    if (request.dimension == 0)
    {
        return core::Status(core::StatusCode::InvalidArgument, "QueryRequest.dimension must be greater than zero.");
    }

    // dimension must match vector size
    // prevents runtime vector mismatch errors
    if (request.dimension != request.query_vector.size())
    {
        return core::Status(core::StatusCode::InvalidArgument, "QueryRequest.dimension must match query_vector.size().");
    }

    // top_k must be positive
    // otherwise query result is meaningless
    if (request.top_k == 0)
    {
        return core::Status(core::StatusCode::InvalidArgument, "QueryRequest.top_k must be greater than zero.");
    }

    // validate isolation scope
    core::Status isolation_status = ValidateIsolationScope(request);

    // if isolation fails return immediately
    if (!isolation_status.IsOk())
    {
        return isolation_status;
    }

    // validate time range consistency
    if (request.time_range.start.has_value() &&
        request.time_range.end.has_value() &&
        request.time_range.start.value() > request.time_range.end.value())
    {
        return core::Status(core::StatusCode::InvalidArgument, "QueryRequest.time_range.start cannot be greater than end.");
    }

    // validation successful
    return core::Status::Ok();
}

/**
 * @brief Validates compatibility between a query and an embedding.
 *
 * Ensures:
 * - embedding space matches
 * - dimension matches
 * - distance metric matches
 *
 * @param request Query request
 * @param record Embedding record
 * @return core::Status Validation result
 */
core::Status QueryValidation::ValidateQueryEmbeddingCompatibility(const QueryRequest& request,
                                                                  const core::EmbeddingRecord& record)
{
    // embedding space mismatch means vectors are not comparable
    if (request.embedding_space_id != record.embedding_space_id)
    {
        return core::Status(core::StatusCode::InvalidArgument,
                            "QueryRequest and EmbeddingRecord embedding_space_id do not match.");
    }

    // dimension mismatch prevents safe vector operations
    if (request.dimension != record.dimension)
    {
        return core::Status(core::StatusCode::InvalidArgument,
                            "QueryRequest and EmbeddingRecord dimension do not match.");
    }

    // distance metric must match for correct similarity computation
    if (request.distance_metric != record.distance_metric)
    {
        return core::Status(core::StatusCode::InvalidArgument,
                            "QueryRequest and EmbeddingRecord distance_metric do not match.");
    }

    // compatibility confirmed
    return core::Status::Ok();
}

/**
 * @brief Validates isolation scope in a query.
 *
 * Ensures tenant, app, agent, user, and session IDs are present.
 *
 * @param request Query request
 * @return core::Status Validation result
 */
core::Status QueryValidation::ValidateIsolationScope(const QueryRequest& request)
{
    // tenant_id is mandatory for multi-tenant isolation
    if (IsEmpty(request.tenant_id))
    {
        return core::Status(core::StatusCode::InvalidArgument, "tenant_id must not be empty.");
    }

    // app_id distinguishes applications within tenant
    if (IsEmpty(request.app_id))
    {
        return core::Status(core::StatusCode::InvalidArgument, "app_id must not be empty.");
    }

    // agent_id distinguishes agents within application
    if (IsEmpty(request.agent_id))
    {
        return core::Status(core::StatusCode::InvalidArgument, "agent_id must not be empty.");
    }

    // user_id distinguishes end users
    if (IsEmpty(request.user_id))
    {
        return core::Status(core::StatusCode::InvalidArgument, "user_id must not be empty.");
    }

    // session_id distinguishes conversation or session scope
    if (IsEmpty(request.session_id))
    {
        return core::Status(core::StatusCode::InvalidArgument, "session_id must not be empty.");
    }

    // isolation validated successfully
    return core::Status::Ok();
}

}  // namespace query
}  // namespace memoriadb