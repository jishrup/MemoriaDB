#include "storage/disk/segment_write_buffer.hpp"

namespace memoriadb
{
namespace storage
{

SegmentWriteBuffer::SegmentWriteBuffer(std::uint64_t max_buffer_size_bytes)
                                      : max_buffer_size_bytes_(max_buffer_size_bytes),
                                        buffer_()
{
}

bool SegmentWriteBuffer::Append(std::ostream& output, const std::vector<std::uint8_t>& bytes)
{
    buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());

    if (buffer_.size() >= max_buffer_size_bytes_)
    {
        return Flush(output);
    }

    return true;
}

bool SegmentWriteBuffer::Flush(std::ostream& output)
{
    if (buffer_.empty())
    {
        return output.good();
    }

    output.write(reinterpret_cast<const char*>(buffer_.data()), static_cast<std::streamsize>(buffer_.size()));

    if (!output.good())
    {
        return false;
    }

    buffer_.clear();
    return true;
}

std::uint64_t SegmentWriteBuffer::Size() const
{
    return static_cast<std::uint64_t>(buffer_.size());
}

bool SegmentWriteBuffer::Empty() const
{
    return buffer_.empty();
}

}  // namespace storage
}  // namespace memoriadb