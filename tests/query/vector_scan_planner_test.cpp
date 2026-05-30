#include <gtest/gtest.h>

#include "config/system_config.hpp"
#include "query/vector_scan_planner.hpp"

using namespace memoriadb;

/**
 * @brief Verifies empty statistics select record scan.
 */
TEST(VectorScanPlannerTest, BuildPlanUsesRecordScanForEmptyStatistics)
{
    query::VectorBlockStatistics statistics;

    config::SystemConfig system_config;
    system_config.cache_config.l2_cache_bytes = 4ULL * 1024ULL * 1024ULL;
    system_config.hardware_threads = 8;

    const query::VectorScanPlan plan = query::VectorScanPlanner::BuildPlan(statistics, system_config);

    EXPECT_EQ(plan.strategy, query::VectorScanStrategy::RecordScan);
    EXPECT_EQ(plan.worker_count, 1);
}

/**
 * @brief Verifies small blocks stay on record scan path.
 */
TEST(VectorScanPlannerTest, BuildPlanUsesRecordScanForSmallBlocks)
{
    query::VectorBlockStatistics statistics;
    statistics.vector_count = 1000;
    statistics.dimension = 128;
    statistics.total_vector_bytes = 1000 * 128 * sizeof(float);
    statistics.bytes_per_vector = 128 * sizeof(float);

    config::SystemConfig system_config;
    system_config.cache_config.l2_cache_bytes = 4ULL * 1024ULL * 1024ULL;
    system_config.hardware_threads = 8;

    const query::VectorScanPlan plan = query::VectorScanPlanner::BuildPlan(statistics, system_config);

    EXPECT_EQ(plan.strategy, query::VectorScanStrategy::RecordScan);
    EXPECT_EQ(plan.worker_count, 1);
}

/**
 * @brief Verifies large blocks can select parallel block scan planning.
 */
TEST(VectorScanPlannerTest, BuildPlanUsesParallelBlockScanForLargeBlocks)
{
    query::VectorBlockStatistics statistics;
    statistics.vector_count = 100000;
    statistics.dimension = 512;
    statistics.total_vector_bytes = 100000 * 512 * sizeof(float);
    statistics.bytes_per_vector = 512 * sizeof(float);

    config::SystemConfig system_config;
    system_config.cache_config.l2_cache_bytes = 4ULL * 1024ULL * 1024ULL;
    system_config.hardware_threads = 8;

    const query::VectorScanPlan plan = query::VectorScanPlanner::BuildPlan(statistics, system_config);

    EXPECT_EQ(plan.strategy, query::VectorScanStrategy::ParallelVectorBlockScan);
    EXPECT_EQ(plan.worker_count, 4);
}