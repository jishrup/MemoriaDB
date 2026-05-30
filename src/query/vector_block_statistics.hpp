#pragma once

#include <cstddef>

#include "query/vector_block.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Statistics describing a VectorBlock layout.
 */
struct VectorBlockStatistics
{
    std::size_t vector_count {0};

    std::size_t dimension {0};

    std::size_t total_vector_bytes {0};

    std::size_t bytes_per_vector {0};
};

/**
 * @brief Computes statistics for a VectorBlock.
 */
class VectorBlockStatisticsBuilder
{
public:
    /**
     * @brief Computes VectorBlock statistics.
     *
     * @param block Input VectorBlock.
     * @return VectorBlockStatistics Computed statistics.
     */
    static VectorBlockStatistics Build(const VectorBlock& block);
};

}  // namespace query
}  // namespace memoriadb