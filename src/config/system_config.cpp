#include "config/system_config.hpp"

#include <thread>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace memoriadb
{
namespace config
{
namespace
{

/**
 * @brief Reads a sysctl size value on Apple platforms.
 *
 * @param name Sysctl key.
 * @param fallback Fallback value.
 * @return std::size_t Read value or fallback.
 */
std::size_t ReadAppleSysctlSize(const char* name,
                                std::size_t fallback)
{
#if defined(__APPLE__)
    std::size_t value = 0;
    std::size_t value_size = sizeof(value);

    if (sysctlbyname(name, &value, &value_size, nullptr, 0) == 0)
    {
        return value;
    }
#endif

    return fallback;
}

/**
 * @brief Detects SIMD mode for the current build target.
 *
 * @return SimdMode Detected SIMD mode.
 */
SimdMode DetectSimdMode()
{
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    return SimdMode::Neon;
#elif defined(__AVX512F__)
    return SimdMode::Avx512;
#elif defined(__AVX2__)
    return SimdMode::Avx2;
#else
    return SimdMode::ScalarOnly;
#endif
}

/**
 * @brief Detects cache configuration for the current machine.
 *
 * @return CacheConfig Detected cache configuration.
 */
CacheConfig DetectCacheConfig()
{
    CacheConfig cache_config;

#if defined(__APPLE__)
    cache_config.l1_data_cache_bytes = ReadAppleSysctlSize("hw.l1dcachesize", 64ULL * 1024ULL);
    cache_config.l1_instruction_cache_bytes = ReadAppleSysctlSize("hw.l1icachesize", 128ULL * 1024ULL);
    cache_config.l2_cache_bytes = ReadAppleSysctlSize("hw.l2cachesize", 4ULL * 1024ULL * 1024ULL);
    cache_config.l3_cache_bytes = ReadAppleSysctlSize("hw.l3cachesize", 0);
    cache_config.cache_line_bytes = ReadAppleSysctlSize("hw.cachelinesize", 64);
#else
    cache_config.l1_data_cache_bytes = 64ULL * 1024ULL;
    cache_config.l1_instruction_cache_bytes = 128ULL * 1024ULL;
    cache_config.l2_cache_bytes = 4ULL * 1024ULL * 1024ULL;
    cache_config.l3_cache_bytes = 0;
    cache_config.cache_line_bytes = 64;
#endif

    return cache_config;
}

}  // namespace

/**
 * @brief Detects default system configuration for the current machine.
 *
 * @return SystemConfig Detected system configuration.
 */
SystemConfig DetectSystemConfig()
{
    SystemConfig config;
    config.simd_mode = DetectSimdMode();
    config.cache_config = DetectCacheConfig();
    config.hardware_threads = std::thread::hardware_concurrency();

    if (config.hardware_threads == 0)
    {
        config.hardware_threads = 1;
    }

    return config;
}

/**
 * @brief Computes cache-aware prefetch distance for vector scan workloads.
 *
 * The heuristic uses vector byte width and cache line size to choose a small
 * forward prefetch window. Small vectors avoid aggressive prefetching because
 * they are cheap to access and prefetching too far ahead can add overhead.
 *
 * Larger vectors get a slightly larger prefetch distance because each candidate
 * spans more cache lines and benefits more from overlapping memory access.
 *
 * @param dimension Vector dimension.
 * @param system_config Detected system configuration.
 * @return std::size_t Candidate prefetch distance.
 */
std::size_t ComputeVectorScanPrefetchDistance(std::size_t dimension, const SystemConfig& system_config)
{
    const std::size_t vector_bytes = dimension * sizeof(float);

    const std::size_t cache_line_bytes = system_config.cache_config.cache_line_bytes == 0 ? 64 : system_config.cache_config.cache_line_bytes;

    const std::size_t cache_lines_per_vector = (vector_bytes + cache_line_bytes - 1) / cache_line_bytes;

    std::size_t prefetch_distance = cache_lines_per_vector / 8;

    if (prefetch_distance < 1)
    {
        prefetch_distance = 1;
    }

    if (prefetch_distance > 8)
    {
        prefetch_distance = 8;
    }

    return prefetch_distance;
}

}  // namespace config
}  // namespace memoriadb