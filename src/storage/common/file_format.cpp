#include "storage/common/file_format.hpp"

#include <cstring>

namespace memoriadb
{
namespace storage
{

/**
 * @brief Returns the fixed MemoriaDB segment file magic number.
 *
 * @return std::array<char, 8> Segment file magic number.
 */
std::array<char, 8> FileFormat::GetMagicNumber()
{
    return {'M', 'E', 'M', 'D', 'B', 'S', 'E', 'G'};
}

/**
 * @brief Creates a FileHeader for the given segment type and id.
 *
 * @param segment_type Type of segment file.
 * @param segment_id Monotonic segment identifier.
 * @param created_at Segment creation timestamp.
 * @return FileHeader Initialized file header.
 */
FileHeader FileFormat::CreateFileHeader(SegmentType segment_type,
                                        std::uint64_t segment_id,
                                        std::uint64_t created_at)
{
    FileHeader header;
    header.magic_number = GetMagicNumber();
    header.format_version = 1;
    header.segment_type = segment_type;
    header.segment_id = segment_id;
    header.created_at = created_at;
    header.header_size = static_cast<std::uint32_t>(sizeof(FileHeader));
    header.reserved = 0;

    return header;
}

/**
 * @brief Creates a RecordHeader for the given record type and payload.
 *
 * @param record_type Type of record payload.
 * @param payload Serialized payload bytes.
 * @return RecordHeader Initialized record header.
 */
RecordHeader FileFormat::CreateRecordHeader(RecordType record_type,
                                            const std::vector<std::uint8_t>& payload)
{
    RecordHeader header;
    header.record_type = record_type;
    header.record_version = 1;
    header.payload_size = static_cast<std::uint64_t>(payload.size());
    header.record_crc = ComputeChecksum(payload);
    header.reserved = 0;

    return header;
}

/**
 * @brief Returns true if the given file header has a valid magic number.
 *
 * @param header File header to validate.
 * @return true If magic number is valid.
 * @return false Otherwise.
 */
bool FileFormat::IsValidMagicNumber(const FileHeader& header)
{
    return header.magic_number == GetMagicNumber();
}

/**
 * @brief Computes a checksum over the given payload bytes.
 *
 * Phase 1.5 uses a simple FNV-1a style checksum to keep the implementation
 * small and deterministic.
 *
 * @param payload Payload bytes.
 * @return std::uint32_t Computed checksum.
 */
std::uint32_t FileFormat::ComputeChecksum(const std::vector<std::uint8_t>& payload)
{
    constexpr std::uint32_t kOffsetBasis = 2166136261U;
    constexpr std::uint32_t kPrime = 16777619U;

    std::uint32_t checksum = kOffsetBasis;

    for (const std::uint8_t byte : payload)
    {
        // FNV-1a mixes each byte into the checksum using xor and multiplication.
        checksum ^= static_cast<std::uint32_t>(byte);
        checksum *= kPrime;
    }

    return checksum;
}

/**
 * @brief Writes a FileHeader to an output stream.
 *
 * @param output Output stream.
 * @param header File header to write.
 * @return true If write succeeded.
 * @return false Otherwise.
 */
bool FileFormat::WriteFileHeader(std::ostream& output, const FileHeader& header)
{
    // Write each field explicitly so the format remains easy to evolve later.
    if (!WriteValue(output, header.magic_number))
    {
        return false;
    }

    if (!WriteValue(output, header.format_version))
    {
        return false;
    }

    if (!WriteValue(output, header.segment_type))
    {
        return false;
    }

    if (!WriteValue(output, header.segment_id))
    {
        return false;
    }

    if (!WriteValue(output, header.created_at))
    {
        return false;
    }

    if (!WriteValue(output, header.header_size))
    {
        return false;
    }

    if (!WriteValue(output, header.reserved))
    {
        return false;
    }

    return output.good();
}

/**
 * @brief Reads a FileHeader from an input stream.
 *
 * @param input Input stream.
 * @param header Destination file header.
 * @return true If read succeeded.
 * @return false Otherwise.
 */
bool FileFormat::ReadFileHeader(std::istream& input, FileHeader& header)
{
    if (!ReadValue(input, header.magic_number))
    {
        return false;
    }

    if (!ReadValue(input, header.format_version))
    {
        return false;
    }

    if (!ReadValue(input, header.segment_type))
    {
        return false;
    }

    if (!ReadValue(input, header.segment_id))
    {
        return false;
    }

    if (!ReadValue(input, header.created_at))
    {
        return false;
    }

    if (!ReadValue(input, header.header_size))
    {
        return false;
    }

    if (!ReadValue(input, header.reserved))
    {
        return false;
    }

    return input.good();
}

/**
 * @brief Writes a RecordHeader to an output stream.
 *
 * @param output Output stream.
 * @param header Record header to write.
 * @return true If write succeeded.
 * @return false Otherwise.
 */
bool FileFormat::WriteRecordHeader(std::ostream& output, const RecordHeader& header)
{
    if (!WriteValue(output, header.record_type))
    {
        return false;
    }

    if (!WriteValue(output, header.record_version))
    {
        return false;
    }

    if (!WriteValue(output, header.payload_size))
    {
        return false;
    }

    if (!WriteValue(output, header.record_crc))
    {
        return false;
    }

    if (!WriteValue(output, header.reserved))
    {
        return false;
    }

    return output.good();
}

/**
 * @brief Reads a RecordHeader from an input stream.
 *
 * @param input Input stream.
 * @param header Destination record header.
 * @return true If read succeeded.
 * @return false Otherwise.
 */
bool FileFormat::ReadRecordHeader(std::istream& input, RecordHeader& header)
{
    if (!ReadValue(input, header.record_type))
    {
        return false;
    }

    if (!ReadValue(input, header.record_version))
    {
        return false;
    }

    if (!ReadValue(input, header.payload_size))
    {
        return false;
    }

    if (!ReadValue(input, header.record_crc))
    {
        return false;
    }

    if (!ReadValue(input, header.reserved))
    {
        return false;
    }

    return input.good();
}

/**
 * @brief Serializes a string using length-prefixed encoding.
 *
 * @param output Output stream.
 * @param value String value to serialize.
 * @return true If serialization succeeded.
 * @return false Otherwise.
 */
bool FileFormat::WriteString(std::ostream& output, const std::string& value)
{
    const std::uint32_t length = static_cast<std::uint32_t>(value.size());

    // Write length first so the reader knows exactly how many bytes follow.
    if (!WriteValue(output, length))
    {
        return false;
    }

    output.write(value.data(), static_cast<std::streamsize>(length));

    return output.good();
}

/**
 * @brief Deserializes a length-prefixed string from an input stream.
 *
 * @param input Input stream.
 * @param value Destination string.
 * @return true If deserialization succeeded.
 * @return false Otherwise.
 */
bool FileFormat::ReadString(std::istream& input, std::string& value)
{
    std::uint32_t length = 0;

    if (!ReadValue(input, length))
    {
        return false;
    }

    value.resize(length);

    if (length == 0)
    {
        return input.good();
    }

    input.read(value.data(), static_cast<std::streamsize>(length));

    return input.good();
}

/**
 * @brief Serializes an optional string using a presence flag.
 *
 * @param output Output stream.
 * @param value Optional string to serialize.
 * @return true If serialization succeeded.
 * @return false Otherwise.
 */
bool FileFormat::WriteOptionalString(std::ostream& output,
                                     const std::optional<std::string>& value)
{
    const std::uint8_t present_flag = value.has_value() ? 1U : 0U;

    // Write the presence flag first so the reader knows whether a payload exists.
    if (!WriteValue(output, present_flag))
    {
        return false;
    }

    if (!value.has_value())
    {
        return output.good();
    }

    return WriteString(output, value.value());
}

/**
 * @brief Deserializes an optional string using a presence flag.
 *
 * @param input Input stream.
 * @param value Destination optional string.
 * @return true If deserialization succeeded.
 * @return false Otherwise.
 */
bool FileFormat::ReadOptionalString(std::istream& input,
                                    std::optional<std::string>& value)
{
    std::uint8_t present_flag = 0;

    if (!ReadValue(input, present_flag))
    {
        return false;
    }

    if (present_flag == 0)
    {
        value = std::nullopt;
        return input.good();
    }

    std::string string_value;

    if (!ReadString(input, string_value))
    {
        return false;
    }

    value = string_value;
    return true;
}

/**
 * @brief Serializes a string map using entry-count-prefixed encoding.
 *
 * @param output Output stream.
 * @param values Map to serialize.
 * @return true If serialization succeeded.
 * @return false Otherwise.
 */
bool FileFormat::WriteStringMap(std::ostream& output,
                                const std::map<std::string, std::string>& values)
{
    const std::uint32_t entry_count = static_cast<std::uint32_t>(values.size());

    // Write the number of entries first so the reader knows how many pairs follow.
    if (!WriteValue(output, entry_count))
    {
        return false;
    }

    for (const auto& entry : values)
    {
        if (!WriteString(output, entry.first))
        {
            return false;
        }

        if (!WriteString(output, entry.second))
        {
            return false;
        }
    }

    return output.good();
}

/**
 * @brief Deserializes a string map using entry-count-prefixed encoding.
 *
 * @param input Input stream.
 * @param values Destination map.
 * @return true If deserialization succeeded.
 * @return false Otherwise.
 */
bool FileFormat::ReadStringMap(std::istream& input,
                               std::map<std::string, std::string>& values)
{
    std::uint32_t entry_count = 0;

    if (!ReadValue(input, entry_count))
    {
        return false;
    }

    values.clear();

    for (std::uint32_t entry_index = 0; entry_index < entry_count; entry_index++)
    {
        std::string key;
        std::string value;

        if (!ReadString(input, key))
        {
            return false;
        }

        if (!ReadString(input, value))
        {
            return false;
        }

        values.emplace(std::move(key), std::move(value));
    }

    return true;
}

/**
 * @brief Writes raw payload bytes to an output stream.
 *
 * @param output Output stream.
 * @param payload Payload bytes.
 * @return true If write succeeded.
 * @return false Otherwise.
 */
bool FileFormat::WritePayload(std::ostream& output,
                              const std::vector<std::uint8_t>& payload)
{
    if (payload.empty())
    {
        return output.good();
    }

    output.write(reinterpret_cast<const char*>(payload.data()),
                 static_cast<std::streamsize>(payload.size()));

    return output.good();
}

/**
 * @brief Reads raw payload bytes from an input stream.
 *
 * @param input Input stream.
 * @param payload_size Number of bytes to read.
 * @param payload Destination payload bytes.
 * @return true If read succeeded.
 * @return false Otherwise.
 */
bool FileFormat::ReadPayload(std::istream& input,
                             std::uint64_t payload_size,
                             std::vector<std::uint8_t>& payload)
{
    payload.resize(static_cast<std::size_t>(payload_size));

    if (payload_size == 0)
    {
        return input.good();
    }

    input.read(reinterpret_cast<char*>(payload.data()),
               static_cast<std::streamsize>(payload_size));

    return input.good();
}

}  // namespace storage
}  // namespace memoriadb