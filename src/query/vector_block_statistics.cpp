#include "query/vector_block_statistics.hpp"

namespace memoriadb
{
namespace query
{

VectorBlockStatistics VectorBlockStatisticsBuilder::Build(const VectorBlock& block)
{
    VectorBlockStatistics statistics;

    statistics.vector_count = block.vector_count;
    statistics.dimension = block.dimension;

    statistics.total_vector_bytes = block.vector_data.size() * sizeof(float);

    statistics.bytes_per_vector = block.vector_count == 0 ? 0 : statistics.total_vector_bytes / block.vector_count;

    return statistics;
}

}  // namespace query
}  // namespace memoriadb