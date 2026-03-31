#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/types.hpp"

namespace memoriadb
{
namespace core
{

/**
 * @brief Enumerates the similarity or distance metric used for vector search.
 *
 * The stored metric must be compatible between query vectors and indexed vectors.
 */
enum class DistanceMetric
{
    Cosine = 0,
    L2,
    DotProduct
};

/**
 * @brief Stores one embedding representation for a logical content object.
 *
 * One ContentRecord may have multiple EmbeddingRecords.
 * This separation keeps content identity stable while allowing
 * multiple embedding models, re-embedding, and multimodal projections.
 */
struct EmbeddingRecord
{
    EmbeddingId embedding_id {0};                            // Unique identifier for the embedding entry.
    ContentId content_id {0};                                // Identifier of the content object this embedding belongs to.
    std::string embedding_space_id;                          // Compatibility domain for retrieval.
    std::string embedding_model;                             // Name or identifier of the embedding model or provider.
    std::uint32_t dimension {0};                             // Dimensionality of the stored vector.
    DistanceMetric distance_metric {DistanceMetric::Cosine}; // Distance or similarity metric used for comparison.
    std::string modality_projection;                         // Projection type such as text image transcript or multimodal.
    std::string source_field;                                // Source field used to generate the embedding.
    std::vector<float> vector;                               // Dense vector payload.
    Timestamp created_at {0};                                // Creation timestamp for the embedding entry.
};

}  // namespace core
}  // namespace memoriadb