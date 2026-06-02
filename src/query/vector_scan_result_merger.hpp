#pragma once

#include <cstdint>
#include <vector>

#include "query/vector_scan.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Merges partition-local vector scan results into a global top-k result set.
 */
class VectorScanResultMerger
{
public:
    /**
     * @brief Merges multiple partition result sets into one globally ranked top-k result set.
     *
     * @param partition_results Partition-local scan responses.
     * @param top_k Maximum number of global results to return.
     * @return VectorScanResponse Merged scan response.
     */
    static VectorScanResponse Merge(const std::vector<VectorScanResponse>& partition_results,
                                    std::uint32_t top_k);
};

}  // namespace query
}  // namespace memoriadb