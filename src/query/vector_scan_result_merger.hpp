#pragma once

#include <cstdint>
#include <vector>

#include "query/query_request.hpp"
#include "query/vector_scan.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Merges partition-local vector scan results into a final top-k result set.
 */
class VectorScanResultMerger
{
public:
    /**
     * @brief Merges multiple vector scan responses into one ranked response.
     *
     * @param request Query request containing top-k.
     * @param partition_responses Partition-local scan responses.
     * @return VectorScanResponse Final merged scan response.
     */
    static VectorScanResponse Merge(const QueryRequest& request,
                                    const std::vector<VectorScanResponse>& partition_responses);
};

}  // namespace query
}  // namespace memoriadb