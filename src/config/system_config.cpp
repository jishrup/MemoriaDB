#include "config/system_config.hpp"

namespace memoriadb
{
namespace config
{

/**
 * @brief Detects default system configuration for the current build target.
 *
 * @return SystemConfig Detected system configuration.
 */
SystemConfig DetectSystemConfig()
{
    SystemConfig config;

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    config.simd_mode = SimdMode::Neon;
#elif defined(__AVX512F__)
    config.simd_mode = SimdMode::Avx512;
#elif defined(__AVX2__)
    config.simd_mode = SimdMode::Avx2;
#else
    config.simd_mode = SimdMode::ScalarOnly;
#endif

    return config;
}

}  // namespace config
}  // namespace memoriadb