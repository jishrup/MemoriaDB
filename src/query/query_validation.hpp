#pragma once

#include "core/embedding_record.hpp"
#include "core/status.hpp"
#include "query/query_request.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Utility class for validating Phase 1 query contracts.
 *
 * Query validation is kept in the query layer so that core does not depend on
 * query-layer structures. This keeps layering cleaner and avoids namespace
 * coupling between core and query modules.
 */
class QueryValidation
{
public:
    /**
     * @brief Validates a QueryRequest before execution.
     *
     * Checks query vector presence, dimension consistency, embedding space,
     * top_k, and isolation scope.
     *
     * @param request Query request to validate.
     * @return core::Status Validation status.
     */
    static core::Status ValidateQueryRequest(const QueryRequest& request);

    /**
     * @brief Validates compatibility between a query and an embedding record.
     *
     * Phase 1 retrieval requires explicit compatibility across:
     * - embedding_space_id
     * - dimension
     * - distance_metric
     *
     * @param request Query request.
     * @param record Indexed embedding record.
     * @return core::Status Validation status.
     */
    static core::Status ValidateQueryEmbeddingCompatibility(const QueryRequest& request,
                                                            const core::EmbeddingRecord& record);

private:
    /**
     * @brief Validates common isolation scope fields in a query.
     *
     * @param request Query request.
     * @return core::Status Validation status.
     */
    static core::Status ValidateIsolationScope(const QueryRequest& request);
};

}  // namespace query
}  // namespace memoriadb