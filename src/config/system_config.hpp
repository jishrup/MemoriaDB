#pragma once

#include <cstddef>

namespace memoriadb
{
namespace config
{

enum class SimdMode
{
    Auto,
    ScalarOnly,
    Neon,
    Avx2,
    Avx512
};

/**
 * @brief Describes detected cache topology for the current machine.
 */
struct CacheConfig
{
    std::size_t l1_data_cache_bytes {0};
    std::size_t l1_instruction_cache_bytes {0};
    std::size_t l2_cache_bytes {0};
    std::size_t l3_cache_bytes {0};
    std::size_t cache_line_bytes {64};
};

/**
 * @brief Stores global system-level execution configuration.
 */
struct SystemConfig
{
    SimdMode simd_mode {SimdMode::Auto};
    CacheConfig cache_config {};
    std::size_t hardware_threads {1};
};

SystemConfig DetectSystemConfig();

/**
 * @brief Computes cache-aware prefetch distance for vector scan workloads.
 *
 * @param dimension Vector dimension.
 * @param system_config Detected system configuration.
 * @return std::size_t Candidate prefetch distance.
 */
std::size_t ComputeVectorScanPrefetchDistance(std::size_t dimension, const SystemConfig& system_config);

}  // namespace config
}  // namespace memoriadb