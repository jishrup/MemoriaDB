#pragma once

#include <cstdint>
#include <ostream>
#include <vector>

namespace memoriadb
{
namespace storage
{

/**
 * @brief Buffered append writer for segment files.
 *
 * SegmentWriteBuffer accumulates serialized record entries in memory and writes
 * them to the active segment file in larger chunks.
 *
 * This reduces syscall frequency compared to writing every record immediately.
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
     * If the incoming record does not fit in the remaining buffer space, the
     * existing buffer is flushed first. Very large records are written directly
     * after flushing pending buffered data.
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

private:
    std::uint64_t max_buffer_size_bytes_; // Maximum number of bytes held before flushing.
    std::vector<std::uint8_t> buffer_;    // Pending serialized bytes not yet written.
};

}  // namespace storage
}  // namespace memoriadb