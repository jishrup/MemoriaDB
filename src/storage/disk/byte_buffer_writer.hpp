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
 * @brief Utility for appending binary values directly into a byte buffer.
 *
 * This avoids the slower path:
 *
 * ostringstream -> string -> vector<uint8_t>
 *
 * and writes directly into std::vector<uint8_t>.
 */
class ByteBufferWriter
{
public:
    /**
     * @brief Constructs a writer over an external byte buffer.
     *
     * @param buffer Destination byte buffer.
     */
    explicit ByteBufferWriter(std::vector<std::uint8_t>& buffer);

    /**
     * @brief Appends a trivially copyable value to the buffer.
     *
     * @tparam T Value type.
     * @param value Value to append.
     */
    template <typename T>
    void WriteValue(const T& value)
    {
        const std::uint8_t* raw_bytes = reinterpret_cast<const std::uint8_t*>(&value);

        buffer_.insert(buffer_.end(), raw_bytes, raw_bytes + sizeof(T));
    }

    /**
     * @brief Appends a string as length-prefixed bytes.
     *
     * Format:
     * - uint32 length
     * - raw string bytes
     *
     * @param value String to append.
     */
    void WriteString(const std::string& value);

    /**
     * @brief Appends a float vector as length-prefixed float bytes.
     *
     * Format:
     * - uint32 length
     * - float[length]
     *
     * @param values Float vector to append.
     */
    void WriteFloatVector(const std::vector<float>& values);

private:
    std::vector<std::uint8_t>& buffer_; // Destination byte buffer.
};

}  // namespace storage
}  // namespace memoriadb