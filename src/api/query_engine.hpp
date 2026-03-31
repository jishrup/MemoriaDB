#pragma once

#include "src/core/status.hpp"
#include "src/query/query_request.hpp"
#include "src/query/query_result.hpp"

namespace memoriadb
{
namespace api
{

/**
 * @brief Result wrapper for query execution.
 *
 * Search returns both an execution status and a structured query response.
 */
struct SearchResult
{
    core::Status status;                // Operation status.
    query::QueryResponse response;      // Returned query response.
};

/**
 * @brief Abstract query execution contract for MemoriaDB Phase 1.
 *
 * QueryEngine executes retrieval requests over stored content and embedding data.
 *
 * Phase 1 responsibilities:
 * - accept precomputed query vectors
 * - validate compatibility constraints
 * - execute exact retrieval over compatible embedding spaces
 * - apply metadata, temporal, and isolation filters
 * - resolve vector hits back to content backed results
 *
 * This interface intentionally does not expose internal planner or storage details.
 */
class QueryEngine
{
public:
    /**
     * @brief Virtual destructor for interface type.
     */
    virtual ~QueryEngine() = default;

    /**
     * @brief Executes a retrieval query.
     *
     * QueryRequest must already contain a precomputed query vector in Phase 1.
     * Internal embedding generation is intentionally outside the Phase 1 boundary.
     *
     * @param request Query request containing vector and filter constraints.
     * @return SearchResult Status and query response.
     */
    virtual SearchResult Search(const query::QueryRequest& request) const = 0;
};

}  // namespace api
}  // namespace memoriadb