#pragma once

#include <cstdint>
#include <ostream>
#include <vector>

namespace memoriadb
{
namespace storage
{

/**
 * @brief Runtime statistics for SegmentWriteBuffer.
 *
 * These counters help measure whether logical appends are being coalesced into
 * fewer physical writes.
 */
struct SegmentWriteBufferStats
{
    std::uint64_t append_calls {0};        // Number of logical append calls.
    std::uint64_t flush_calls {0};         // Number of flush calls that wrote buffered bytes.
    std::uint64_t direct_write_calls {0};  // Number of oversized direct writes.
    std::uint64_t buffered_bytes {0};      // Total bytes accepted into the buffer.
    std::uint64_t written_bytes {0};       // Total bytes written to the output stream.
};

/**
 * @brief Buffered append writer for segment files.
 */
class SegmentWriteBuffer
{
public:
    /**
     * @brief Constructs a segment write buffer.
     *
     * @param max_buffer_size_bytes Maximum buffered bytes before flushing.
     */
    explicit SegmentWriteBuffer(std::uint64_t max_buffer_size_bytes);

    /**
     * @brief Appends serialized bytes to the buffer.
     *
     * @param output Active output stream.
     * @param bytes Serialized record bytes.
     * @return true If append/write succeeded.
     * @return false Otherwise.
     */
    bool Append(std::ostream& output, const std::vector<std::uint8_t>& bytes);

    /**
     * @brief Flushes all buffered bytes to the output stream.
     *
     * @param output Active output stream.
     * @return true If flush succeeded.
     * @return false Otherwise.
     */
    bool Flush(std::ostream& output);

    /**
     * @brief Returns the number of currently buffered bytes.
     *
     * @return std::uint64_t Buffered byte count.
     */
    std::uint64_t Size() const;

    /**
     * @brief Returns the configured buffer capacity.
     *
     * @return std::uint64_t Buffer capacity in bytes.
     */
    std::uint64_t Capacity() const;

    /**
     * @brief Returns true if there are no pending buffered bytes.
     *
     * @return true If buffer is empty.
     * @return false Otherwise.
     */
    bool Empty() const;

    /**
     * @brief Returns current write buffer statistics.
     *
     * @return SegmentWriteBufferStats Current statistics snapshot.
     */
    SegmentWriteBufferStats GetStats() const;

    /**
     * @brief Resets write buffer statistics.
     */
    void ResetStats();

private:
    std::uint64_t max_buffer_size_bytes_; // Maximum number of bytes held before flushing.
    std::vector<std::uint8_t> buffer_;    // Pending serialized bytes not yet written.
    SegmentWriteBufferStats stats_;       // Runtime batching and write statistics.
};

}  // namespace storage
}  // namespace memoriadb