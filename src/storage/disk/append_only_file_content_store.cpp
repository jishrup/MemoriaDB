#include "storage/disk/append_only_file_content_store.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <iomanip>
#include <ios>
#include <map>
#include <optional>
#include <sstream>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <unistd.h>

#include "core/validation.hpp"
#include "storage/disk/file_format.hpp"

namespace memoriadb
{
namespace storage
{
namespace
{

/**
 * @brief Returns the current timestamp placeholder for segment creation.
 *
 * Phase 1.5 segment creation does not yet depend on a system clock contract, so
 * this returns zero until a dedicated time source is introduced.
 *
 * @return std::uint64_t Segment creation timestamp placeholder.
 */
std::uint64_t GetSegmentCreatedAt()
{
    return 0;
}

/**
 * @brief Writes an optional fixed-size value using a presence flag.
 *
 * @tparam T Value type.
 * @param output Output stream.
 * @param value Optional value to serialize.
 * @return bool True on success.
 */
template <typename T>
bool WriteOptionalValue(std::ostream& output, const std::optional<T>& value)
{
    const std::uint8_t present_flag = value.has_value() ? 1U : 0U;

    if (!FileFormat::WriteValue(output, present_flag))
    {
        return false;
    }

    if (!value.has_value())
    {
        return output.good();
    }

    return FileFormat::WriteValue(output, value.value());
}

/**
 * @brief Reads an optional fixed-size value using a presence flag.
 *
 * @tparam T Value type.
 * @param input Input stream.
 * @param value Destination optional value.
 * @return bool True on success.
 */
template <typename T>
bool ReadOptionalValue(std::istream& input, std::optional<T>& value)
{
    std::uint8_t present_flag = 0;

    if (!FileFormat::ReadValue(input, present_flag))
    {
        return false;
    }

    if (present_flag == 0)
    {
        value = std::nullopt;
        return input.good();
    }

    T parsed_value {};

    if (!FileFormat::ReadValue(input, parsed_value))
    {
        return false;
    }

    value = parsed_value;
    return true;
}

/**
 * @brief Converts an unordered string map into an ordered string map.
 *
 * Ordered serialization keeps the on-disk representation deterministic.
 *
 * @param input Input unordered map.
 * @return std::map<std::string, std::string> Ordered map.
 */
std::map<std::string, std::string> ToOrderedMap(const std::unordered_map<std::string, std::string>& input)
{
    return std::map<std::string, std::string>(input.begin(), input.end());
}

/**
 * @brief Converts an ordered string map into an unordered string map.
 *
 * @param input Input ordered map.
 * @return std::unordered_map<std::string, std::string> Unordered map.
 */
std::unordered_map<std::string, std::string> ToUnorderedMap(const std::map<std::string, std::string>& input)
{
    return std::unordered_map<std::string, std::string>(input.begin(), input.end());
}

/**
 * @brief Extracts a content segment id from a file name.
 *
 * Expected format: content_segment_<id>.mem
 *
 * @param file_name File name to parse.
 * @param segment_id Destination segment id.
 * @return true If parsing succeeded.
 * @return false Otherwise.
 */
bool TryParseContentSegmentId(const std::string& file_name, std::uint64_t& segment_id)
{
    const std::string prefix = "content_segment_";
    const std::string suffix = ".mem";

    if (file_name.rfind(prefix, 0) != 0)
    {
        return false;
    }

    if (file_name.size() <= prefix.size() + suffix.size())
    {
        return false;
    }

    if (file_name.substr(file_name.size() - suffix.size()) != suffix)
    {
        return false;
    }

    const std::string numeric_part = file_name.substr(prefix.size(), file_name.size() - prefix.size() - suffix.size());

    if (numeric_part.empty())
    {
        return false;
    }

    for (const char character : numeric_part)
    {
        if (!std::isdigit(static_cast<unsigned char>(character)))
        {
            return false;
        }
    }

    segment_id = static_cast<std::uint64_t>(std::stoull(numeric_part));
    return true;
}

}  // namespace

/**
 * @brief Constructs a file-backed append-only content store for one tenant.
 *
 * @param tenant_id Tenant identifier used for physical partitioning.
 * @param config File store configuration.
 */
AppendOnlyFileContentStore::AppendOnlyFileContentStore(const core::TenantId& tenant_id,
                                                       const FileStoreConfig& config)
                                                      : mutex_(),
                                                        tenant_id_(tenant_id),
                                                        config_(config),
                                                        tenant_directory_(GetTenantDirectory()),
                                                        active_segment_path_(),
                                                        active_segment_id_(0),
                                                        active_segment_size_bytes_(0),
                                                        active_output_stream_(),
                                                        records_by_id_(),
                                                        latest_external_lookup_(),
                                                        write_buffer_(config.write_buffer_size_bytes)
{
    // Constructor intentionally avoids throwing. Initialization is performed
    // best-effort here, and operational methods return Status on failures.
    InitializeDirectory();
    LoadExistingSegments();
    OpenOrCreateActiveSegment();
}

/** 
* @brief Flushes the active write buffer
*/
AppendOnlyFileContentStore::~AppendOnlyFileContentStore()
{
    if (active_output_stream_.is_open())
    {
        write_buffer_.Flush(active_output_stream_);
        active_output_stream_.flush();
        active_output_stream_.close();
    }
}

/**
 * @brief Appends a new content record.
 *
 * @param record Content record to append.
 * @return core::Status Append operation status.
 */
core::Status AppendOnlyFileContentStore::AppendContentRecord(const core::ContentRecord& record)
{
    // Enforce physical partitioning correctness.
    if (record.tenant_id != tenant_id_)
    {
        return core::Status(core::StatusCode::InvalidArgument, "ContentRecord tenant_id does not match file store tenant.");
    }

    // note : can be avoided
    core::Status validation_status = core::Validation::ValidateContentRecord(record);

    if (!validation_status.IsOk())
    {
        return validation_status;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    if (records_by_id_.find(record.content_id) != records_by_id_.end())
    {
        return core::Status(core::StatusCode::AlreadyExists, "ContentRecord with the given content_id already exists.");
    }

    core::Status append_status = AppendRecordToActiveSegment(record);

    if (!append_status.IsOk())
    {
        return append_status;
    }

    IndexRecord(record);
    return core::Status::Ok();
}

/**
 * @brief Fetches a content record by content identifier.
 *
 * @param content_id Content identifier.
 * @return GetContentRecordResult Result containing status and optional record.
 */
GetContentRecordResult AppendOnlyFileContentStore::GetContentRecordById(core::ContentId content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    const auto iterator = records_by_id_.find(content_id);

    if (iterator == records_by_id_.end())
    {
        return GetContentRecordResult
        {
            core::Status(core::StatusCode::NotFound, "ContentRecord not found."),
            std::nullopt
        };
    }

    return GetContentRecordResult
    {
        core::Status::Ok(),
        iterator->second
    };
}

/**
 * @brief Fetches the latest content record for a scoped external object identifier.
 *
 * @param tenant_id Tenant identifier.
 * @param app_id Application identifier.
 * @param agent_id Agent identifier.
 * @param user_id User identifier.
 * @param session_id Session identifier.
 * @param external_object_id Client supplied stable identity.
 * @return GetContentRecordResult Result containing status and optional latest record.
 */
GetContentRecordResult AppendOnlyFileContentStore::GetLatestContentRecordByExternalObjectId(const core::TenantId& tenant_id,
                                                                                            const core::AppId& app_id,
                                                                                            const core::AgentId& agent_id,
                                                                                            const core::UserId& user_id,
                                                                                            const core::SessionId& session_id,
                                                                                            const core::ExternalObjectId& external_object_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (tenant_id != tenant_id_)
    {
        return GetContentRecordResult
        {
            core::Status(core::StatusCode::NotFound, "Tenant does not match this file-backed content store."),
            std::nullopt
        };
    }

    const std::string scoped_key = MakeScopedExternalKey(tenant_id,
                                                         app_id,
                                                         agent_id,
                                                         user_id,
                                                         session_id,
                                                         external_object_id);

    const auto latest_iterator = latest_external_lookup_.find(scoped_key);

    if (latest_iterator == latest_external_lookup_.end())
    {
        return GetContentRecordResult
        {
            core::Status(core::StatusCode::NotFound, "Latest ContentRecord for external_object_id not found."),
            std::nullopt
        };
    }

    const auto record_iterator = records_by_id_.find(latest_iterator->second);

    if (record_iterator == records_by_id_.end())
    {
        return GetContentRecordResult
        {
            core::Status(core::StatusCode::InternalError, "Latest external object lookup is inconsistent."),
            std::nullopt
        };
    }

    return GetContentRecordResult
    {
        core::Status::Ok(),
        record_iterator->second
    };
}

/**
 * @brief Flushes buffered content writes to the active segment.
 *
 * This is the explicit batch boundary used by MemoryWriter::Flush().
 * It always drains the write buffer and flushes the output stream, even when
 * flush_on_append is disabled.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileContentStore::Flush()
{
    std::lock_guard<std::mutex> lock(mutex_);

    core::Status buffer_status = FlushWriteBufferToStream();

    if (!buffer_status.IsOk())
    {
        return buffer_status;
    }

    core::Status stream_status = FlushOutputStream();

    if (!stream_status.IsOk())
    {
        return stream_status;
    }

    if (config_.fsync_on_append)
    {
        return FsyncActiveSegment();
    }

    return core::Status::Ok();
}

/**
 * @brief Returns runtime statistics for the file-backed content store.
 *
 * @return FileStoreStats Current store statistics.
 */
FileStoreStats AppendOnlyFileContentStore::GetStats() const
{
    std::lock_guard<std::mutex> lock(mutex_);

    FileStoreStats stats;
    stats.write_buffer_stats = write_buffer_.GetStats();

    return stats;
}

/**
 * @brief Ensures the tenant directory exists.
 *
 * @return core::Status Directory initialization status.
 */
core::Status AppendOnlyFileContentStore::InitializeDirectory()
{
    std::error_code error_code;
    std::filesystem::create_directories(tenant_directory_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to create tenant directory for content store.");
    }

    return core::Status::Ok();
}

/**
 * @brief Loads all existing content segments and rebuilds indexes.
 *
 * @return core::Status Load status.
 */
core::Status AppendOnlyFileContentStore::LoadExistingSegments()
{
    std::lock_guard<std::mutex> lock(mutex_);

    records_by_id_.clear();
    latest_external_lookup_.clear();

    const std::vector<std::uint64_t> segment_ids = DiscoverContentSegmentIds();

    for (const std::uint64_t segment_id : segment_ids)
    {
        const std::filesystem::path segment_path = MakeSegmentPath(segment_id);
        core::Status load_status = LoadSegment(segment_path);

        if (!load_status.IsOk())
        {
            return load_status;
        }

        active_segment_id_ = segment_id;
        active_segment_path_ = segment_path;
    }

    return core::Status::Ok();
}

/**
 * @brief Opens or creates the active content segment for append operations.
 *
 * @return core::Status Open status.
 */
core::Status AppendOnlyFileContentStore::OpenOrCreateActiveSegment()
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (active_output_stream_.is_open())
    {
        active_output_stream_.close();
    }

    if (active_segment_id_ == 0)
    {
        active_segment_id_ = 1;
        active_segment_path_ = MakeSegmentPath(active_segment_id_);

        std::ofstream create_stream(active_segment_path_, std::ios::binary | std::ios::trunc);

        if (!create_stream.is_open())
        {
            return core::Status(core::StatusCode::InternalError, "Failed to create active content segment.");
        }

        const FileHeader file_header = FileFormat::CreateFileHeader(SegmentType::Content,
                                                                    active_segment_id_,
                                                                    GetSegmentCreatedAt());

        if (!FileFormat::WriteFileHeader(create_stream, file_header))
        {
            return core::Status(core::StatusCode::InternalError, "Failed to write content segment header.");
        }

        create_stream.flush();
        create_stream.close();
    }

    active_output_stream_.open(active_segment_path_, std::ios::binary | std::ios::out | std::ios::app);

    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open active content segment for append.");
    }

    std::error_code error_code;
    active_segment_size_bytes_ = std::filesystem::file_size(active_segment_path_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to determine active content segment size.");
    }

    return core::Status::Ok();
}

/**
 * @brief Seals the current segment logically and creates a new active segment.
 *
 * @return core::Status Rotation status.
 */
core::Status AppendOnlyFileContentStore::SealAndRotateSegment()
{
    if (active_output_stream_.is_open())
    {
        // Flush buffered data first (critical for correctness)
        core::Status flush_status = FlushAccordingToConfig();

        if (!flush_status.IsOk())
        {
            return flush_status;
        }

        active_output_stream_.close();
    }

    active_segment_id_++;
    active_segment_path_ = MakeSegmentPath(active_segment_id_);
    active_segment_size_bytes_ = 0;

    std::ofstream create_stream(active_segment_path_, std::ios::binary | std::ios::trunc);

    if (!create_stream.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to create rotated content segment.");
    }

    const FileHeader file_header = FileFormat::CreateFileHeader(SegmentType::Content,
                                                                active_segment_id_,
                                                                GetSegmentCreatedAt());

    if (!FileFormat::WriteFileHeader(create_stream, file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to write rotated content segment header.");
    }

    create_stream.flush();
    create_stream.close();

    active_output_stream_.open(active_segment_path_, std::ios::binary | std::ios::out | std::ios::app);

    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open rotated content segment for append.");
    }

    std::error_code error_code;
    active_segment_size_bytes_ = std::filesystem::file_size(active_segment_path_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to determine rotated content segment size.");
    }

    return core::Status::Ok();
}

/**
 * @brief Returns true if the active segment should be rotated before appending.
 *
 * @param additional_bytes Bytes that would be appended.
 * @return true If rotation is required.
 * @return false Otherwise.
 */
bool AppendOnlyFileContentStore::ShouldRotateSegment(std::uint64_t additional_bytes) const
{
    return (active_segment_size_bytes_ + additional_bytes) > config_.max_segment_size_bytes;
}

/**
 * @brief Returns the tenant directory path.
 *
 * @return std::filesystem::path Tenant-scoped storage directory.
 */
std::filesystem::path AppendOnlyFileContentStore::GetTenantDirectory() const
{
    return config_.root_data_directory / ("tenant_" + tenant_id_);
}

/**
 * @brief Returns the full path for a content segment id.
 *
 * @param segment_id Segment identifier.
 * @return std::filesystem::path Segment file path.
 */
std::filesystem::path AppendOnlyFileContentStore::MakeSegmentPath(std::uint64_t segment_id) const
{
    std::ostringstream file_name;
    file_name << "content_segment_"
              << std::setw(6)
              << std::setfill('0')
              << segment_id
              << ".mem";

    return tenant_directory_ / file_name.str();
}

/**
 * @brief Returns all discovered content segment ids sorted in ascending order.
 *
 * @return std::vector<std::uint64_t> Sorted content segment ids.
 */
std::vector<std::uint64_t> AppendOnlyFileContentStore::DiscoverContentSegmentIds() const
{
    std::vector<std::uint64_t> segment_ids;

    if (!std::filesystem::exists(tenant_directory_))
    {
        return segment_ids;
    }

    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(tenant_directory_))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }

        std::uint64_t segment_id = 0;

        if (!TryParseContentSegmentId(entry.path().filename().string(), segment_id))
        {
            continue;
        }

        segment_ids.push_back(segment_id);
    }

    std::sort(segment_ids.begin(), segment_ids.end());
    return segment_ids;
}

/**
 * @brief Loads one content segment and rebuilds indexes from it.
 *
 * @param segment_path Segment file path.
 * @return core::Status Load status.
 */
core::Status AppendOnlyFileContentStore::LoadSegment(const std::filesystem::path& segment_path)
{
    std::ifstream input(segment_path, std::ios::binary);

    if (!input.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open content segment during startup load.");
    }

    FileHeader file_header;

    if (!FileFormat::ReadFileHeader(input, file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to read content segment file header.");
    }

    if (!FileFormat::IsValidMagicNumber(file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Invalid content segment file magic number.");
    }

    if (file_header.segment_type != SegmentType::Content)
    {
        return core::Status(core::StatusCode::InternalError, "Segment type mismatch while loading content segment.");
    }

    while (true)
    {
        RecordHeader record_header;

        if (!FileFormat::ReadRecordHeader(input, record_header))
        {
            if (input.eof())
            {
                input.clear();
                break;
            }

            input.clear();
            break;
        }

        if (record_header.record_type != RecordType::Content)
        {
            return core::Status(core::StatusCode::InternalError, "Non-content record found inside content segment.");
        }

        std::vector<std::uint8_t> payload;

        if (!FileFormat::ReadPayload(input, record_header.payload_size, payload))
        {
            input.clear();
            break;
        }

        if (FileFormat::ComputeChecksum(payload) != record_header.record_crc)
        {
            break;
        }

        core::ContentRecord record;
        core::Status deserialize_status = DeserializeContentRecord(payload, record);

        if (!deserialize_status.IsOk())
        {
            return deserialize_status;
        }

        // Only load records belonging to this physical tenant partition.
        if (record.tenant_id == tenant_id_)
        {
            IndexRecord(record);
        }
    }

    return core::Status::Ok();
}

/**
 * @brief Appends one serialized record entry to the active content segment using buffered writes.
 *
 * Phase 1.5 change:
 * - Record entries are first serialized into memory
 * - Then appended to a write buffer
 * - Buffer flushes based on configured threshold
 *
 * This reduces small I/O writes and aligns with real storage system behavior.
 *
 * @param record Content record to append.
 * @return core::Status Append status.
 */
core::Status AppendOnlyFileContentStore::AppendRecordToActiveSegment(const core::ContentRecord& record)
{
    // Step 1: Serialize payload
    std::vector<std::uint8_t> payload;
    core::Status serialization_status = SerializeContentRecord(record, payload);

    if (!serialization_status.IsOk())
    {
        return serialization_status;
    }

    // Step 2: Create record header
    const RecordHeader record_header = FileFormat::CreateRecordHeader(RecordType::Content, payload);

    // Step 3: Serialize full record entry into memory
    std::ostringstream record_output(std::ios::binary);

    if (!FileFormat::WriteRecordHeader(record_output, record_header) || !FileFormat::WritePayload(record_output, payload))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize content record entry.");
    }

    const std::string record_bytes_string = record_output.str();

    const std::vector<std::uint8_t> record_entry_bytes(record_bytes_string.begin(), record_bytes_string.end());

    const std::uint64_t record_size = static_cast<std::uint64_t>(record_entry_bytes.size());

    // Step 4: Segment rotation check
    if (ShouldRotateSegment(record_size))
    {
        // Flush buffered writes before rotating segment
        core::Status flush_status = FlushAccordingToConfig();

        if (!flush_status.IsOk())
        {
            return flush_status;
        }

        core::Status rotate_status = SealAndRotateSegment();

        if (!rotate_status.IsOk())
        {
            return rotate_status;
        }
    }

    // Step 5: Ensure stream is valid
    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Active content segment is not open.");
    }

    // Step 6: Append to write buffer (NOT directly to file)
    if (!write_buffer_.Append(active_output_stream_, record_entry_bytes))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to append content record to write buffer.");
    }

    // Step 7: Apply durability policy
    if (config_.flush_on_append || config_.fsync_on_append)
    {
        core::Status flush_status = FlushAccordingToConfig();

        if (!flush_status.IsOk())
        {
            return flush_status;
        }
    }

    // Step 8: Update segment size
    active_segment_size_bytes_ += record_size;

    return core::Status::Ok();
}

/**
 * @brief Serializes a ContentRecord into payload bytes.
 *
 * @param record Content record to serialize.
 * @param payload Destination payload bytes.
 * @return core::Status Serialization status.
 */
core::Status AppendOnlyFileContentStore::SerializeContentRecord(const core::ContentRecord& record,
                                                                std::vector<std::uint8_t>& payload) const
{
    std::ostringstream output(std::ios::binary);

    if (!FileFormat::WriteValue(output, record.content_id) ||
        !FileFormat::WriteString(output, record.tenant_id) ||
        !FileFormat::WriteString(output, record.app_id) ||
        !FileFormat::WriteString(output, record.agent_id) ||
        !FileFormat::WriteString(output, record.user_id) ||
        !FileFormat::WriteString(output, record.session_id) ||
        !FileFormat::WriteString(output, record.external_object_id) ||
        !FileFormat::WriteValue(output, record.modality) ||
        !FileFormat::WriteOptionalString(output, record.raw_text) ||
        !FileFormat::WriteOptionalString(output, record.blob_ref) ||
        !FileFormat::WriteStringMap(output, ToOrderedMap(record.metadata)) ||
        !FileFormat::WriteStringMap(output, ToOrderedMap(record.provenance)) ||
        !FileFormat::WriteValue(output, record.created_at) ||
        !FileFormat::WriteValue(output, record.updated_at) ||
        !WriteOptionalValue(output, record.valid_from) ||
        !WriteOptionalValue(output, record.valid_to) ||
        !FileFormat::WriteValue(output, record.version_number) ||
        !WriteOptionalValue(output, record.supersedes_content_id) ||
        !FileFormat::WriteValue(output, record.importance_score) ||
        !FileFormat::WriteString(output, record.importance_source) ||
        !FileFormat::WriteValue(output, record.pinned) ||
        !FileFormat::WriteValue(output, record.access_count) ||
        !FileFormat::WriteValue(output, record.last_accessed_at))
    {
        return core::Status(core::StatusCode::InternalError,"Failed to serialize ContentRecord.");
    }

    const std::string bytes = output.str();
    payload.assign(bytes.begin(), bytes.end());

    return core::Status::Ok();
}

/**
 * @brief Deserializes a ContentRecord from payload bytes.
 *
 * @param payload Serialized payload bytes.
 * @param record Destination content record.
 * @return core::Status Deserialization status.
 */
core::Status AppendOnlyFileContentStore::DeserializeContentRecord(const std::vector<std::uint8_t>& payload,
                                                                  core::ContentRecord& record) const
{
    std::string buffer(payload.begin(), payload.end());
    std::istringstream input(buffer, std::ios::binary);

    std::map<std::string, std::string> metadata;
    std::map<std::string, std::string> provenance;

    if (!FileFormat::ReadValue(input, record.content_id) ||
        !FileFormat::ReadString(input, record.tenant_id) ||
        !FileFormat::ReadString(input, record.app_id) ||
        !FileFormat::ReadString(input, record.agent_id) ||
        !FileFormat::ReadString(input, record.user_id) ||
        !FileFormat::ReadString(input, record.session_id) ||
        !FileFormat::ReadString(input, record.external_object_id) ||
        !FileFormat::ReadValue(input, record.modality) ||
        !FileFormat::ReadOptionalString(input, record.raw_text) ||
        !FileFormat::ReadOptionalString(input, record.blob_ref) ||
        !FileFormat::ReadStringMap(input, metadata) ||
        !FileFormat::ReadStringMap(input, provenance) ||
        !FileFormat::ReadValue(input, record.created_at) ||
        !FileFormat::ReadValue(input, record.updated_at) ||
        !ReadOptionalValue(input, record.valid_from) ||
        !ReadOptionalValue(input, record.valid_to) ||
        !FileFormat::ReadValue(input, record.version_number) ||
        !ReadOptionalValue(input, record.supersedes_content_id) ||
        !FileFormat::ReadValue(input, record.importance_score) ||
        !FileFormat::ReadString(input, record.importance_source) ||
        !FileFormat::ReadValue(input, record.pinned) ||
        !FileFormat::ReadValue(input, record.access_count) ||
        !FileFormat::ReadValue(input, record.last_accessed_at))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to deserialize ContentRecord.");
    }

    record.metadata = ToUnorderedMap(metadata);
    record.provenance = ToUnorderedMap(provenance);

    return core::Status::Ok();
}

/**
 * @brief Updates in-memory indexes after a successful append or load.
 *
 * @param record Content record to index.
 */
void AppendOnlyFileContentStore::IndexRecord(const core::ContentRecord& record)
{
    records_by_id_[record.content_id] = record;

    if (!record.external_object_id.empty())
    {
        const std::string scoped_key = MakeScopedExternalKey(record.tenant_id,
                                                             record.app_id,
                                                             record.agent_id,
                                                             record.user_id,
                                                             record.session_id,
                                                             record.external_object_id);

        latest_external_lookup_[scoped_key] = record.content_id;
    }
}

/**
 * @brief Builds a scoped lookup key for an external object identifier.
 *
 * @param tenant_id Tenant identifier.
 * @param app_id Application identifier.
 * @param agent_id Agent identifier.
 * @param user_id User identifier.
 * @param session_id Session identifier.
 * @param external_object_id Client supplied stable identity.
 * @return std::string Scoped lookup key.
 */
std::string AppendOnlyFileContentStore::MakeScopedExternalKey(const core::TenantId& tenant_id,
                                                              const core::AppId& app_id,
                                                              const core::AgentId& agent_id,
                                                              const core::UserId& user_id,
                                                              const core::SessionId& session_id,
                                                              const core::ExternalObjectId& external_object_id)
{
    return tenant_id + "|" +
           app_id + "|" +
           agent_id + "|" +
           user_id + "|" +
           session_id + "|" +
           external_object_id;
}

/**
 * @brief Applies append-time durability behavior based on store configuration.
 *
 * If both flush_on_append and fsync_on_append are disabled, this method does
 * nothing so SegmentWriteBuffer can batch multiple logical appends.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileContentStore::FlushAccordingToConfig()
{
    if (!config_.flush_on_append && !config_.fsync_on_append)
    {
        return core::Status::Ok();
    }

    core::Status buffer_status = FlushWriteBufferToStream();

    if (!buffer_status.IsOk())
    {
        return buffer_status;
    }

    core::Status stream_status = FlushOutputStream();

    if (!stream_status.IsOk())
    {
        return stream_status;
    }

    if (config_.fsync_on_append)
    {
        return FsyncActiveSegment();
    }

    return core::Status::Ok();
}

/**
 * @brief Flushes pending content write-buffer bytes into the active output stream.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileContentStore::FlushWriteBufferToStream()
{
    if (!write_buffer_.Flush(active_output_stream_))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to flush write buffer to content segment.");
    }

    return core::Status::Ok();
}

/**
 * @brief Flushes the active content output stream.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileContentStore::FlushOutputStream()
{
    active_output_stream_.flush();

    if (!active_output_stream_.good())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to flush active content segment.");
    }

    return core::Status::Ok();
}

/**
 * @brief Applies fsync to the active content segment.
 *
 * @return core::Status Fsync status.
 */
core::Status AppendOnlyFileContentStore::FsyncActiveSegment()
{
    const int native_fd = ::open(active_segment_path_.c_str(), O_RDONLY);

    if (native_fd < 0)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open active content segment for fsync.");
    }

    const int sync_result = ::fsync(native_fd);
    const int close_result = ::close(native_fd);

    if (sync_result != 0 || close_result != 0)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to fsync active content segment.");
    }

    return core::Status::Ok();
}

}  // namespace storage
}  // namespace memoriadb