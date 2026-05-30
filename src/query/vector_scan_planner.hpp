#pragma once

#include "config/system_config.hpp"
#include "query/vector_block_statistics.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Defines the selected vector scan execution strategy.
 */
enum class VectorScanStrategy
{
    RecordScan,
    VectorBlockScan,
    ParallelVectorBlockScan
};

/**
 * @brief Stores the selected vector scan execution plan.
 */
struct VectorScanPlan
{
    VectorScanStrategy strategy {VectorScanStrategy::RecordScan};
    std::size_t worker_count {1};
};

/**
 * @brief Builds vector scan execution plans from system and block statistics.
 */
class VectorScanPlanner
{
public:
    /**
     * @brief Builds a vector scan execution plan.
     *
     * @param statistics VectorBlock layout statistics.
     * @param system_config Detected system configuration.
     * @return VectorScanPlan Selected scan plan.
     */
    static VectorScanPlan BuildPlan(const VectorBlockStatistics& statistics,
                                    const config::SystemConfig& system_config);
};

}  // namespace query
}  // namespace memoriadb