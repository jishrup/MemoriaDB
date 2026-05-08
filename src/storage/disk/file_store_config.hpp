#pragma once

#include <cstdint>
#include <filesystem>

namespace memoriadb
{
namespace storage
{

/**
 * @brief Configuration for Phase 1.5 file-backed stores.
 *
 * This configuration controls:
 * - segment rollover size
 * - write buffering behavior
 * - durability behavior
 * - root storage location
 *
 * Phase 1.5 uses the same configuration model across content, embedding,
 * and relationship stores so storage behavior remains consistent.
 */
struct FileStoreConfig
{
    std::filesystem::path root_data_directory {"data"};                // Root directory for all persistent storage.
    std::uint64_t max_segment_size_bytes {64ULL * 1024ULL * 1024ULL};  // Default segment rollover size: 64 MB.
    std::uint64_t write_buffer_size_bytes {64ULL * 1024ULL};           // Default write buffer size: 64 KB.
    bool flush_on_append {false};                                       // Flush file stream after append.
    bool fsync_on_append {false};                                      // fsync after append when enabled.
};

}  // namespace storage
}  // namespace memoriadb