#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "src/core/embedding_record.hpp"
#include "src/core/modality.hpp"
#include "src/core/types.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Time range filter for temporal queries.
 */
struct TimeRange
{
    std::optional<memoriadb::core::Timestamp> start;  // Optional inclusive lower bound.
    std::optional<memoriadb::core::Timestamp> end;    // Optional inclusive upper bound.
};

/**
 * @brief Ranking options for retrieval behavior.
 *
 * Phase 1 keeps ranking controls intentionally small.
 */
struct RankingOptions
{
    bool include_vectors {false};  // Whether result vectors should be returned.
    bool prefer_recent {false};    // Whether ranking may prefer more recent content.
};

/**
 * @brief Core Phase 1 query contract for retrieval.
 *
 * QueryRequest accepts a precomputed query vector.
 * Embedding generation remains external in Phase 1.
 */
struct QueryRequest
{
    std::vector<float> query_vector;                            // Dense query vector.
    std::string embedding_space_id;                             // Embedding space used to select compatible indexed vectors.
    std::uint32_t dimension {0};                                // Dimension of the query vector.
    memoriadb::core::DistanceMetric distance_metric
    {
        memoriadb::core::DistanceMetric::Cosine
    };                                                          // Distance or similarity metric for retrieval.

    std::optional<memoriadb::core::Modality> modality_scope;    // Optional modality restriction for the search.
    std::uint32_t top_k {10};                                   // Number of results requested.

    std::unordered_map<std::string, std::string> filters;       // Simple metadata filter map for Phase 1.
    TimeRange time_range;                                       // Optional temporal range filter.
    RankingOptions ranking_options;                             // Basic ranking controls.

    memoriadb::core::TenantId tenant_id;                        // Tenant scope for retrieval isolation.
    memoriadb::core::AppId app_id;                              // Application scope for retrieval isolation.
    memoriadb::core::AgentId agent_id;                          // Agent scope for retrieval isolation.
    memoriadb::core::UserId user_id;                            // User scope for retrieval isolation.
    memoriadb::core::SessionId session_id;                      // Session scope for retrieval isolation.
};

}  // namespace query
}  // namespace memoriadb