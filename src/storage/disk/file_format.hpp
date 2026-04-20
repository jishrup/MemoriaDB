#pragma once

#include <array>
#include <cstdint>
#include <istream>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace memoriadb
{
namespace storage
{

/**
 * @brief Identifies the type of segment file.
 */
enum class SegmentType : std::uint32_t
{
    Content = 1,
    Embedding = 2,
    Relationship = 3
};

/**
 * @brief Identifies the type of record payload.
 */
enum class RecordType : std::uint32_t
{
    Content = 1,
    Embedding = 2,
    Relationship = 3
};

/**
 * @brief Fixed file header written at the beginning of every segment file.
 *
 * Phase 1.5 keeps the header intentionally small and stable so that segment
 * files are easy to inspect and extend later.
 */
struct FileHeader
{
    std::array<char, 8> magic_number;                 // Magic identifier for MemoriaDB segment files.
    std::uint32_t format_version {1};                 // Physical on-disk format version.
    SegmentType segment_type {SegmentType::Content};  // Type of segment stored in this file.
    std::uint64_t segment_id {0};                     // Monotonic segment identifier.
    std::uint64_t created_at {0};                     // Segment creation timestamp.
    std::uint32_t header_size {0};                    // Size of FileHeader in bytes.
    std::uint32_t reserved {0};                       // Reserved for future use.
};

/**
 * @brief Fixed record header written before every serialized record payload.
 *
 * RecordHeader allows Phase 1.5 readers to:
 * - identify payload type
 * - read variable sized payloads safely
 * - validate payload integrity using checksum
 */
struct RecordHeader
{
    RecordType record_type {RecordType::Content};  // Type of payload that follows.
    std::uint32_t record_version {1};              // Physical payload format version.
    std::uint64_t payload_size {0};                // Payload size in bytes.
    std::uint32_t record_crc {0};                  // Checksum of payload bytes.
    std::uint32_t reserved {0};                    // Reserved for future use.
};

/**
 * @brief Shared file format utility functions for MemoriaDB segment storage.
 *
 * This utility centralizes:
 * - header initialization
 * - checksum computation
 * - primitive serialization helpers
 * - string and map serialization helpers
 *
 * Phase 1.5 uses these helpers to keep file-backed store implementations
 * consistent across content, embedding, and relationship segments.
 */
class FileFormat
{
public:
    /**
     * @brief Returns the fixed MemoriaDB segment file magic number.
     *
     * @return std::array<char, 8> Segment file magic number.
     */
    static std::array<char, 8> GetMagicNumber();

    /**
     * @brief Creates a FileHeader for the given segment type and id.
     *
     * @param segment_type Type of segment file.
     * @param segment_id Monotonic segment identifier.
     * @param created_at Segment creation timestamp.
     * @return FileHeader Initialized file header.
     */
    static FileHeader CreateFileHeader(SegmentType segment_type,
                                       std::uint64_t segment_id,
                                       std::uint64_t created_at);

    /**
     * @brief Creates a RecordHeader for the given record type and payload.
     *
     * The checksum is computed from the payload bytes and stored in the header.
     *
     * @param record_type Type of record payload.
     * @param payload Serialized payload bytes.
     * @return RecordHeader Initialized record header.
     */
    static RecordHeader CreateRecordHeader(RecordType record_type,
                                           const std::vector<std::uint8_t>& payload);

    /**
     * @brief Returns true if the given file header has a valid magic number.
     *
     * @param header File header to validate.
     * @return true If magic number is valid.
     * @return false Otherwise.
     */
    static bool IsValidMagicNumber(const FileHeader& header);

    /**
     * @brief Computes a checksum over the given payload bytes.
     *
     * Phase 1.5 uses a simple checksum implementation to detect corruption
     * and incomplete trailing writes.
     *
     * @param payload Payload bytes.
     * @return std::uint32_t Computed checksum.
     */
    static std::uint32_t ComputeChecksum(const std::vector<std::uint8_t>& payload);

    /**
     * @brief Serializes a fixed-size trivially copyable value to an output stream.
     *
     * @tparam T Value type.
     * @param output Output stream.
     * @param value Value to serialize.
     * @return true If serialization succeeded.
     * @return false Otherwise.
     */
    template <typename T>
    static bool WriteValue(std::ostream& output, const T& value)
    {
        output.write(reinterpret_cast<const char*>(&value), sizeof(T));

        // Return false if the stream entered a failed state during the write.
        return output.good();
    }

    /**
     * @brief Deserializes a fixed-size trivially copyable value from an input stream.
     *
     * @tparam T Value type.
     * @param input Input stream.
     * @param value Destination value.
     * @return true If deserialization succeeded.
     * @return false Otherwise.
     */
    template <typename T>
    static bool ReadValue(std::istream& input, T& value)
    {
        input.read(reinterpret_cast<char*>(&value), sizeof(T));

        // Return false if the stream entered a failed state during the read.
        return input.good();
    }

    /**
     * @brief Writes a FileHeader to an output stream.
     *
     * @param output Output stream.
     * @param header File header to write.
     * @return true If write succeeded.
     * @return false Otherwise.
     */
    static bool WriteFileHeader(std::ostream& output, const FileHeader& header);

    /**
     * @brief Reads a FileHeader from an input stream.
     *
     * @param input Input stream.
     * @param header Destination file header.
     * @return true If read succeeded.
     * @return false Otherwise.
     */
    static bool ReadFileHeader(std::istream& input, FileHeader& header);

    /**
     * @brief Writes a RecordHeader to an output stream.
     *
     * @param output Output stream.
     * @param header Record header to write.
     * @return true If write succeeded.
     * @return false Otherwise.
     */
    static bool WriteRecordHeader(std::ostream& output, const RecordHeader& header);

    /**
     * @brief Reads a RecordHeader from an input stream.
     *
     * @param input Input stream.
     * @param header Destination record header.
     * @return true If read succeeded.
     * @return false Otherwise.
     */
    static bool ReadRecordHeader(std::istream& input, RecordHeader& header);

    /**
     * @brief Serializes a string using length-prefixed encoding.
     *
     * Encoding:
     * - uint32_t length
     * - raw UTF-8 bytes
     *
     * @param output Output stream.
     * @param value String value to serialize.
     * @return true If serialization succeeded.
     * @return false Otherwise.
     */
    static bool WriteString(std::ostream& output, const std::string& value);

    /**
     * @brief Deserializes a length-prefixed string from an input stream.
     *
     * @param input Input stream.
     * @param value Destination string.
     * @return true If deserialization succeeded.
     * @return false Otherwise.
     */
    static bool ReadString(std::istream& input, std::string& value);

    /**
     * @brief Serializes an optional string using a presence flag.
     *
     * Encoding:
     * - uint8_t present_flag
     * - string payload if present
     *
     * @param output Output stream.
     * @param value Optional string to serialize.
     * @return true If serialization succeeded.
     * @return false Otherwise.
     */
    static bool WriteOptionalString(std::ostream& output,
                                    const std::optional<std::string>& value);

    /**
     * @brief Deserializes an optional string using a presence flag.
     *
     * @param input Input stream.
     * @param value Destination optional string.
     * @return true If deserialization succeeded.
     * @return false Otherwise.
     */
    static bool ReadOptionalString(std::istream& input,
                                   std::optional<std::string>& value);

    /**
     * @brief Serializes a string map using entry-count-prefixed encoding.
     *
     * Encoding:
     * - uint32_t entry_count
     * - repeated key/value strings
     *
     * @param output Output stream.
     * @param values Map to serialize.
     * @return true If serialization succeeded.
     * @return false Otherwise.
     */
    static bool WriteStringMap(std::ostream& output,
                               const std::map<std::string, std::string>& values);

    /**
     * @brief Deserializes a string map using entry-count-prefixed encoding.
     *
     * @param input Input stream.
     * @param values Destination map.
     * @return true If deserialization succeeded.
     * @return false Otherwise.
     */
    static bool ReadStringMap(std::istream& input,
                              std::map<std::string, std::string>& values);

    /**
     * @brief Writes raw payload bytes to an output stream.
     *
     * @param output Output stream.
     * @param payload Payload bytes.
     * @return true If write succeeded.
     * @return false Otherwise.
     */
    static bool WritePayload(std::ostream& output,
                             const std::vector<std::uint8_t>& payload);

    /**
     * @brief Reads raw payload bytes from an input stream.
     *
     * The number of bytes read is controlled externally by payload_size
     * stored in the record header.
     *
     * @param input Input stream.
     * @param payload_size Number of bytes to read.
     * @param payload Destination payload bytes.
     * @return true If read succeeded.
     * @return false Otherwise.
     */
    static bool ReadPayload(std::istream& input,
                            std::uint64_t payload_size,
                            std::vector<std::uint8_t>& payload);
};

}  // namespace storage
}  // namespace memoriadb