#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace memoriadb
{
namespace storage
{

/**
 * @brief Utility for reading binary values directly from a byte buffer.
 */
class ByteBufferReader
{
public:
    /**
     * @brief Constructs a reader over an existing byte buffer.
     *
     * @param buffer Source byte buffer.
     */
    explicit ByteBufferReader(const std::vector<std::uint8_t>& buffer);

    /**
     * @brief Reads a trivially copyable value from the buffer.
     *
     * @tparam T Value type.
     * @param value Destination value.
     * @return true If read succeeded.
     * @return false Otherwise.
     */
    template <typename T>
    bool ReadValue(T& value)
    {
        if (offset_ + sizeof(T) > buffer_.size())
        {
            return false;
        }

        std::memcpy(&value, buffer_.data() + offset_, sizeof(T));
        offset_ += sizeof(T);

        return true;
    }

    /**
     * @brief Reads a length-prefixed string from the buffer.
     *
     * @param value Destination string.
     * @return true If read succeeded.
     * @return false Otherwise.
     */
    bool ReadString(std::string& value);

    /**
     * @brief Reads a length-prefixed float vector from the buffer.
     *
     * @param values Destination float vector.
     * @return true If read succeeded.
     * @return false Otherwise.
     */
    bool ReadFloatVector(std::vector<float>& values);

private:
    const std::vector<std::uint8_t>& buffer_; // Source byte buffer.
    std::size_t offset_;                      // Current read offset.
};

}  // namespace storage
}  // namespace memoriadb