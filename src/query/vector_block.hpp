#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/types.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Represents a contiguous vector scan block.
 *
 * VectorBlock reorganizes vector scan inputs into scan-friendly contiguous
 * memory layouts. This reduces pointer chasing and improves cache locality
 * during exact vector scan execution.
 *
 * Phase 2B initially uses this only as a scan-side optimization layer without
 * changing underlying storage layout.
 */
struct VectorBlock
{
    /**
     * @brief Embedding identifiers aligned with vector rows.
     */
    std::vector<core::EmbeddingId> embedding_ids;

    /**
     * @brief Content identifiers aligned with vector rows.
     */
    std::vector<core::ContentId> content_ids;

    /**
     * @brief Contiguous vector storage.
     *
     * Layout:
     *
     * [vector0][vector1][vector2]...
     */
    std::vector<float> vector_data;

    /**
     * @brief Dimension of each vector.
     */
    std::uint32_t dimension {0};

    /**
     * @brief Number of stored vectors.
     */
    std::size_t vector_count {0};
};

}  // namespace query
}  // namespace memoriadb