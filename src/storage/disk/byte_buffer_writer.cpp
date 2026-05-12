#include "storage/disk/byte_buffer_writer.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Constructs a writer over an external byte buffer.
 *
 * @param buffer Destination byte buffer.
 */
ByteBufferWriter::ByteBufferWriter(std::vector<std::uint8_t>& buffer)
                                  : buffer_(buffer)
{
}

/**
 * @brief Appends a string as length-prefixed bytes.
 *
 * @param value String to append.
 */
void ByteBufferWriter::WriteString(const std::string& value)
{
    const std::uint32_t length = static_cast<std::uint32_t>(value.size());

    WriteValue(length);

    if (value.empty())
    {
        return;
    }

    const std::uint8_t* raw_bytes = reinterpret_cast<const std::uint8_t*>(value.data());

    buffer_.insert(buffer_.end(), raw_bytes, raw_bytes + value.size());
}

/**
 * @brief Appends a float vector as length-prefixed float bytes.
 *
 * @param values Float vector to append.
 */
void ByteBufferWriter::WriteFloatVector(const std::vector<float>& values)
{
    const std::uint32_t length = static_cast<std::uint32_t>(values.size());

    WriteValue(length);

    if (values.empty())
    {
        return;
    }

    const std::uint8_t* raw_bytes = reinterpret_cast<const std::uint8_t*>(values.data());

    const std::size_t byte_count = values.size() * sizeof(float);

    buffer_.insert(buffer_.end(), raw_bytes, raw_bytes + byte_count);
}

}  // namespace storage
}  // namespace memoriadb