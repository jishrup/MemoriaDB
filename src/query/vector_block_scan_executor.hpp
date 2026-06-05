#pragma once

#include "query/query_request.hpp"
#include "query/vector_block.hpp"
#include "query/vector_scan.hpp"
#include "query/vector_scan_planner.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Executes VectorBlock scans using a scan execution plan.
 */
class VectorBlockScanExecutor
{
public:
    /**
     * @brief Executes a planned VectorBlock scan.
     *
     * Phase 2C starts with partitioned sequential execution. Parallel workers
     * can later replace the partition loop without changing result semantics.
     *
     * @param request Query request.
     * @param block Contiguous vector block.
     * @param plan Vector scan execution plan.
     * @return VectorScanResponse Scan response.
     */
    static VectorScanResponse Execute(const QueryRequest& request,
                                      const VectorBlock& block,
                                      const VectorScanPlan& plan);
};

}  // namespace query
}  // namespace memoriadb