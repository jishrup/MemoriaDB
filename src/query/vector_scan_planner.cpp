#include "query/vector_scan_planner.hpp"

#include <algorithm>

namespace memoriadb
{
namespace query
{

/**
 * @brief Builds a vector scan execution plan.
 *
 * Current Phase 2B behavior is conservative:
 * - small blocks stay on record-style scan behavior
 * - larger contiguous blocks can use VectorBlock scan
 * - parallel execution is only planned, not executed yet
 *
 * @param statistics VectorBlock layout statistics.
 * @param system_config Detected system configuration.
 * @return VectorScanPlan Selected scan plan.
 */
VectorScanPlan VectorScanPlanner::BuildPlan(const VectorBlockStatistics& statistics,
                                            const config::SystemConfig& system_config)
{
    VectorScanPlan plan;

    if (statistics.vector_count == 0 || statistics.dimension == 0)
    {
        plan.strategy = VectorScanStrategy::RecordScan;
        plan.worker_count = 1;

        return plan;
    }

    if (statistics.total_vector_bytes < system_config.cache_config.l2_cache_bytes)
    {
        plan.strategy = VectorScanStrategy::RecordScan;
        plan.worker_count = 1;

        return plan;
    }

    plan.strategy = VectorScanStrategy::VectorBlockScan;
    plan.worker_count = 1;

    if (statistics.vector_count >= 50000 && system_config.hardware_threads > 1)
    {
        plan.strategy = VectorScanStrategy::ParallelVectorBlockScan;
        plan.worker_count = std::min<std::size_t>(system_config.hardware_threads, 4);
    }

    return plan;
}

}  // namespace query
}  // namespace memoriadb