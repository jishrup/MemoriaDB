#include "storage/disk/byte_buffer_reader.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Constructs a reader over an existing byte buffer.
 *
 * @param buffer Source byte buffer.
 */
ByteBufferReader::ByteBufferReader(const std::vector<std::uint8_t>& buffer)
                                  : buffer_(buffer),
                                    offset_(0)
{
}

/**
 * @brief Reads a length-prefixed string from the buffer.
 *
 * @param value Destination string.
 * @return true If read succeeded.
 * @return false Otherwise.
 */
bool ByteBufferReader::ReadString(std::string& value)
{
    std::uint32_t length = 0;

    if (!ReadValue(length))
    {
        return false;
    }

    if (offset_ + length > buffer_.size())
    {
        return false;
    }

    value.assign(reinterpret_cast<const char*>(buffer_.data() + offset_), length);
    offset_ += length;

    return true;
}

/**
 * @brief Reads a length-prefixed float vector from the buffer.
 *
 * @param values Destination float vector.
 * @return true If read succeeded.
 * @return false Otherwise.
 */
bool ByteBufferReader::ReadFloatVector(std::vector<float>& values)
{
    std::uint32_t length = 0;

    if (!ReadValue(length))
    {
        return false;
    }

    const std::size_t byte_count = static_cast<std::size_t>(length) * sizeof(float);

    if (offset_ + byte_count > buffer_.size())
    {
        return false;
    }

    values.resize(length);

    if (byte_count > 0)
    {
        std::memcpy(values.data(), buffer_.data() + offset_, byte_count);
    }

    offset_ += byte_count;

    return true;
}

}  // namespace storage
}  // namespace memoriadb