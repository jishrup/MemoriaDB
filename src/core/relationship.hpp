// src/core/relationship.hpp
#pragma once

#include <string>

#include "src/core/types.hpp"

namespace memoriadb
{
namespace core
{

/**
 * @brief Represents a directed relationship between two content records.
 *
 * Relationships support lineage, graph expansion, parent child structure,
 * and contextual retrieval.
 */
struct Relationship
{
    ContentId source_content_id {0};  // Source content identifier.
    ContentId target_content_id {0};  // Target content identifier.
    std::string relationship_type;    // Semantic relationship type.
    Timestamp created_at {0};         // Creation timestamp of the relationship entry.
};

}  // namespace core
}  // namespace memoriadb