#include "query/vector_scan_partition.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Builds contiguous scan partitions.
 *
 * @param vector_count Number of vectors to scan.
 * @param worker_count Requested worker count.
 * @return std::vector<VectorScanPartition> Scan partitions.
 */
std::vector<VectorScanPartition> VectorScanPartitionBuilder::Build(std::size_t vector_count,
                                                                   std::size_t worker_count)
{
    std::vector<VectorScanPartition> partitions;

    if (vector_count == 0 || worker_count == 0)
    {
        return partitions;
    }

    const std::size_t partition_count = worker_count > vector_count ? vector_count : worker_count;

    partitions.reserve(partition_count);

    const std::size_t base_partition_size = vector_count / partition_count;
    const std::size_t remaining_vectors = vector_count % partition_count;

    std::size_t current_start_index = 0;

    for (std::size_t partition_index = 0; partition_index < partition_count; partition_index++)
    {
        const std::size_t current_partition_size = base_partition_size + (partition_index < remaining_vectors ? 1 : 0);

        VectorScanPartition partition;
        partition.start_index = current_start_index;
        partition.end_index = current_start_index + current_partition_size;

        partitions.push_back(partition);

        current_start_index = partition.end_index;
    }

    return partitions;
}

}  // namespace query
}  // namespace memoriadb