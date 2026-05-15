#include <gtest/gtest.h>

#include "config/system_config.hpp"

using namespace memoriadb;

/**
 * @brief Verifies that system config detection returns a valid SIMD mode.
 */
TEST(SystemConfigTest, DetectSystemConfigReturnsValidSimdMode)
{
    const config::SystemConfig system_config = config::DetectSystemConfig();

    const bool valid_mode = system_config.simd_mode == config::SimdMode::Auto ||
                            system_config.simd_mode == config::SimdMode::ScalarOnly ||
                            system_config.simd_mode == config::SimdMode::Neon ||
                            system_config.simd_mode == config::SimdMode::Avx2 ||
                            system_config.simd_mode == config::SimdMode::Avx512;

    EXPECT_TRUE(valid_mode);
}


/**
 * @brief Verifies the auto hardware toplogy.
 */
TEST(SystemConfigTest, DetectSystemConfigReturnsUsableHardwareTopology)
{
    const config::SystemConfig system_config = config::DetectSystemConfig();

    EXPECT_GT(system_config.hardware_threads, 0);
    EXPECT_GT(system_config.cache_config.l1_data_cache_bytes, 0);
    EXPECT_GT(system_config.cache_config.l2_cache_bytes, 0);
    EXPECT_GT(system_config.cache_config.cache_line_bytes, 0);
}

/**
 * @brief Verifies default-constructed system config uses automatic SIMD mode.
 */
TEST(SystemConfigTest, DefaultSystemConfigUsesAutoSimdMode)
{
    const config::SystemConfig system_config;

    EXPECT_EQ(system_config.simd_mode, config::SimdMode::Auto);
}

/**
 * @brief Verifies vector scan prefetch distance adapts to vector dimension.
 */
TEST(SystemConfigTest, VectorScanPrefetchDistanceAdaptsToDimension)
{
    config::SystemConfig system_config;
    system_config.cache_config.cache_line_bytes = 64;

    const std::size_t small_distance = config::ComputeVectorScanPrefetchDistance(128, system_config);

    const std::size_t large_distance = config::ComputeVectorScanPrefetchDistance(512, system_config);

    EXPECT_GE(small_distance, 1);
    EXPECT_GE(large_distance, small_distance);
}

/**
 * @brief Verifies vector scan prefetch distance remains bounded.
 */
TEST(SystemConfigTest, VectorScanPrefetchDistanceRemainsBounded)
{
    config::SystemConfig system_config;
    system_config.cache_config.cache_line_bytes = 64;

    const std::size_t prefetch_distance = config::ComputeVectorScanPrefetchDistance(4096, system_config);

    EXPECT_GE(prefetch_distance, 1);
    EXPECT_LE(prefetch_distance, 8);
}