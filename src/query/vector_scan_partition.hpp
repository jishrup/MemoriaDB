#pragma once

#include <cstddef>
#include <vector>

namespace memoriadb
{
namespace query
{

/**
 * @brief Represents a half-open vector scan partition range.
 *
 * The range includes start_index and excludes end_index.
 */
struct VectorScanPartition
{
    std::size_t start_index {0};
    std::size_t end_index {0};
};

/**
 * @brief Builds scan partitions for vector block execution.
 */
class VectorScanPartitionBuilder
{
public:
    /**
     * @brief Builds contiguous scan partitions.
     *
     * @param vector_count Number of vectors to scan.
     * @param worker_count Requested worker count.
     * @return std::vector<VectorScanPartition> Scan partitions.
     */
    static std::vector<VectorScanPartition> Build(std::size_t vector_count,
                                                  std::size_t worker_count);
};

}  // namespace query
}  // namespace memoriadb