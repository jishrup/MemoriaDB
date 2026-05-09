#include "storage/disk/segment_write_buffer.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Constructs a segment write buffer with a configured flush threshold.
 *
 * The buffer reserves capacity up front to reduce reallocations during repeated
 * append operations. If a zero-sized buffer is configured, the implementation
 * falls back to a conservative 64 KB default so buffering remains valid.
 *
 * @param max_buffer_size_bytes Maximum buffered bytes before flushing.
 */
SegmentWriteBuffer::SegmentWriteBuffer(std::uint64_t max_buffer_size_bytes)
                                      : max_buffer_size_bytes_(max_buffer_size_bytes),
                                        buffer_(),
                                        stats_()
{
    // A zero-byte buffer would force broken or meaningless buffering behavior.
    // Use the Phase 1.5 default write buffer size as a safe fallback.
    if (max_buffer_size_bytes_ == 0)
    {
        max_buffer_size_bytes_ = 64ULL * 1024ULL;
    }

    // Reserve once so steady append workloads avoid repeated vector growth.
    buffer_.reserve(static_cast<std::size_t>(max_buffer_size_bytes_));
}

/**
 * @brief Appends serialized record bytes to the write buffer.
 *
 * This method coalesces small serialized records into larger physical writes.
 *
 * Behavior:
 * - empty input is ignored
 * - oversized records are written directly after pending buffered data is flushed
 * - records that do not fit in remaining buffer space trigger a flush first
 * - buffer is flushed when it reaches the configured threshold
 *
 * @param output Active output stream for the segment file.
 * @param bytes Serialized record entry bytes.
 * @return true If append and any required writes succeeded.
 * @return false Otherwise.
 */
bool SegmentWriteBuffer::Append(std::ostream& output, const std::vector<std::uint8_t>& bytes)
{
    stats_.append_calls++;

    if (bytes.empty())
    {
        return output.good();
    }

    // Very large records should not be copied into the internal buffer.
    // Flush pending buffered bytes first, then write the large record directly.
    if (static_cast<std::uint64_t>(bytes.size()) >= max_buffer_size_bytes_)
    {
        if (!Flush(output))
        {
            return false;
        }

        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

        if (!output.good())
        {
            return false;
        }

        stats_.direct_write_calls++;
        stats_.written_bytes += static_cast<std::uint64_t>(bytes.size());

        return true;
    }

    // If this record would overflow the buffer, flush current contents first.
    // This keeps physical writes closer to the configured buffer size.
    const std::uint64_t required_size = static_cast<std::uint64_t>(buffer_.size() + bytes.size());

    if (required_size > max_buffer_size_bytes_)
    {
        if (!Flush(output))
        {
            return false;
        }
    }

    // Append the serialized record entry to the pending byte buffer.
    buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
    stats_.buffered_bytes += static_cast<std::uint64_t>(bytes.size());

    // Flush exactly when threshold is reached so callers do not need to reason
    // about the internal buffer capacity.
    if (static_cast<std::uint64_t>(buffer_.size()) >= max_buffer_size_bytes_)
    {
        return Flush(output);
    }

    return true;
}

/**
 * @brief Writes all pending buffered bytes to the output stream.
 *
 * Flush only moves bytes from SegmentWriteBuffer into the provided output
 * stream. Higher-level store code is still responsible for applying durability
 * policy such as std::ostream::flush or fsync.
 *
 * @param output Active output stream for the segment file.
 * @return true If buffered bytes were written successfully.
 * @return false Otherwise.
 */
bool SegmentWriteBuffer::Flush(std::ostream& output)
{
    if (buffer_.empty())
    {
        return output.good();
    }

    const std::uint64_t bytes_to_write = static_cast<std::uint64_t>(buffer_.size());

    output.write(reinterpret_cast<const char*>(buffer_.data()), static_cast<std::streamsize>(buffer_.size()));

    if (!output.good())
    {
        return false;
    }

    stats_.flush_calls++;
    stats_.written_bytes += bytes_to_write;

    // Keep capacity for reuse; clear only resets logical size.
    buffer_.clear();
    return true;
}

/**
 * @brief Returns the current number of pending buffered bytes.
 *
 * @return std::uint64_t Buffered byte count.
 */
std::uint64_t SegmentWriteBuffer::Size() const
{
    return static_cast<std::uint64_t>(buffer_.size());
}

/**
 * @brief Returns the configured maximum buffer capacity.
 *
 * @return std::uint64_t Buffer capacity in bytes.
 */
std::uint64_t SegmentWriteBuffer::Capacity() const
{
    return max_buffer_size_bytes_;
}

/**
 * @brief Returns whether the write buffer has no pending bytes.
 *
 * @return true If no bytes are buffered.
 * @return false Otherwise.
 */
bool SegmentWriteBuffer::Empty() const
{
    return buffer_.empty();
}

/**
 * @brief Returns current SegmentWriteBuffer statistics.
 *
 * @return SegmentWriteBufferStats Current statistics snapshot.
 */
SegmentWriteBufferStats SegmentWriteBuffer::GetStats() const
{
    return stats_;
}

/**
 * @brief Resets SegmentWriteBuffer statistics.
 */
void SegmentWriteBuffer::ResetStats()
{
    stats_ = SegmentWriteBufferStats {};
}

}  // namespace storage
}  // namespace memoriadb