#pragma once

namespace memoriadb
{
namespace config
{

/**
 * @brief Defines SIMD execution mode for hardware-aware query execution.
 *
 * Auto allows MemoriaDB to select the best supported implementation for the
 * current machine. ScalarOnly disables SIMD and forces portable scalar kernels.
 */
enum class SimdMode
{
    Auto,
    ScalarOnly,
    Neon,
    Avx2,
    Avx512
};

/**
 * @brief Stores global system-level execution configuration.
 *
 * SystemConfig owns hardware and execution feature choices. It intentionally
 * does not include storage-specific settings such as segment size, write buffer
 * size, or fsync behavior.
 */
struct SystemConfig
{
    SimdMode simd_mode {SimdMode::Auto};
};

/**
 * @brief Detects default system configuration for the current build target.
 *
 * Phase 2 starts with compile-time SIMD detection. Later phases can extend this
 * with runtime CPU feature detection, cache topology, thread count, NUMA, and
 * GPU capability discovery.
 *
 * @return SystemConfig Detected system configuration.
 */
SystemConfig DetectSystemConfig();

}  // namespace config
}  // namespace memoriadb