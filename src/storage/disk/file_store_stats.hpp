#pragma once

#include "storage/disk/segment_write_buffer.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Runtime statistics for a file-backed store.
 *
 * This currently exposes write-buffer statistics so Phase 2 write batching can
 * be measured without breaking storage abstraction boundaries.
 */
struct FileStoreStats
{
    SegmentWriteBufferStats write_buffer_stats; // Statistics from the active segment write buffer.
};

}  // namespace storage
}  // namespace memoriadb