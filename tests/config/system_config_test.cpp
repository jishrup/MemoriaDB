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
 * @brief Verifies default-constructed system config uses automatic SIMD mode.
 */
TEST(SystemConfigTest, DefaultSystemConfigUsesAutoSimdMode)
{
    const config::SystemConfig system_config;

    EXPECT_EQ(system_config.simd_mode, config::SimdMode::Auto);
}