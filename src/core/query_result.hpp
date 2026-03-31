// src/query/query_result.hpp
#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "src/core/modality.hpp"
#include "src/core/types.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Represents one ranked retrieval hit.
 *
 * Query results return content backed information rather than only vectors.
 * Vectors may optionally be included for debugging or advanced clients.
 */
struct QueryResult
{
    memoriadb::core::ContentId content_id {0};             // Identifier of the matched content record.
    float score {0.0F};                                    // Retrieval score for the match.
    memoriadb::core::Modality modality
    {
        memoriadb::core::Modality::Text
    };                                                     // Modality of the matched content.
    std::optional<std::string> content_ref;                // Optional reference to the underlying content object.
    std::optional<std::string> snippet;                    // Optional text snippet or preview.
    std::unordered_map<std::string, std::string> metadata; // Metadata returned with the result.
    memoriadb::core::Timestamp created_at {0};             // Creation timestamp of the matched content.
    std::optional<std::vector<float>> vector;              // Optional returned vector for debugging or advanced clients.
};

/**
 * @brief Collection of retrieval results.
 */
struct QueryResponse
{
    std::vector<QueryResult> results;  // Ranked result list.
};

}  // namespace query
}  // namespace memoriadb