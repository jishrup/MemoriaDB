#pragma once

#include <cstdint>
#include <ostream>
#include <vector>

namespace memoriadb
{
namespace storage
{

/**
 * @brief Buffered append writer used by Phase 1.5 segment stores.
 *
 * The buffer reduces tiny writes by accumulating serialized record entries
 * before writing them to the active segment file.
 */
class SegmentWriteBuffer
{
public:
    /**
     * @brief Constructs a segment write buffer.
     *
     * @param max_buffer_size_bytes Maximum buffered bytes before automatic flush.
     */
    explicit SegmentWriteBuffer(std::uint64_t max_buffer_size_bytes);

    /**
     * @brief Appends bytes to the buffer and flushes when threshold is reached.
     *
     * @param output Active output stream.
     * @param bytes Serialized record entry bytes.
     * @return true If append and any required flush succeeded.
     * @return false Otherwise.
     */
    bool Append(std::ostream& output, const std::vector<std::uint8_t>& bytes);

    /**
     * @brief Flushes buffered bytes to the output stream.
     *
     * @param output Active output stream.
     * @return true If flush succeeded.
     * @return false Otherwise.
     */
    bool Flush(std::ostream& output);

    /**
     * @brief Returns current buffered byte count.
     *
     * @return std::uint64_t Buffered byte count.
     */
    std::uint64_t Size() const;

    /**
     * @brief Returns true if buffer has no pending bytes.
     *
     * @return true If empty.
     * @return false Otherwise.
     */
    bool Empty() const;

private:
    std::uint64_t max_buffer_size_bytes_;       // Flush threshold for buffered writes.
    std::vector<std::uint8_t> buffer_;          // Pending bytes not yet written to file.
};

}  // namespace storage
}  // namespace memoriadb