#include "storage/disk/append_only_file_relationship_store.hpp"

#include <algorithm>
#include <cctype>
#include <fcntl.h>
#include <iomanip>
#include <ios>
#include <sstream>
#include <system_error>
#include <unistd.h>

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
 * @return std::uint64_t Segment creation timestamp placeholder.
 */
std::uint64_t GetSegmentCreatedAt()
{
    return 0;
}

/**
 * @brief Extracts a relationship segment id from a file name.
 *
 * Expected format:
 * relationship_segment_<id>.mem
 *
 * @param file_name File name to parse.
 * @param segment_id Destination segment id.
 * @return true If parsing succeeded.
 * @return false Otherwise.
 */
bool TryParseRelationshipSegmentId(const std::string& file_name, std::uint64_t& segment_id)
{
    const std::string prefix = "relationship_segment_";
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

AppendOnlyFileRelationshipStore::AppendOnlyFileRelationshipStore(const core::TenantId& tenant_id,
                                                                 const FileStoreConfig& config)
                                                                 : mutex_(),
                                                                   tenant_id_(tenant_id),
                                                                   config_(config),
                                                                   tenant_directory_(GetTenantDirectory()),
                                                                   active_segment_path_(),
                                                                   active_segment_id_(0),
                                                                   active_segment_size_bytes_(0),
                                                                   active_output_stream_(),
                                                                   relationships_by_source_content_id_(),
                                                                   relationships_by_target_content_id_(),
                                                                   write_buffer_(config.write_buffer_size_bytes)
{
    InitializeDirectory();
    LoadExistingSegments();
    OpenOrCreateActiveSegment();
}

/** 
* @brief Flushes the active write buffer
*/
AppendOnlyFileRelationshipStore::~AppendOnlyFileRelationshipStore()
{
    if (active_output_stream_.is_open())
    {
        write_buffer_.Flush(active_output_stream_);
        active_output_stream_.flush();
        active_output_stream_.close();
    }
}

core::Status AppendOnlyFileRelationshipStore::AppendRelationship(const core::Relationship& relationship)
{
    std::lock_guard<std::mutex> lock(mutex_);

    core::Status append_status = AppendRelationshipToActiveSegment(relationship);

    if (!append_status.IsOk())
    {
        return append_status;
    }

    IndexRelationship(relationship);
    return core::Status::Ok();
}

GetRelationshipsResult AppendOnlyFileRelationshipStore::GetRelationshipsBySourceContentId(core::ContentId source_content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    const auto iterator = relationships_by_source_content_id_.find(source_content_id);

    if (iterator == relationships_by_source_content_id_.end())
    {
        return GetRelationshipsResult
        {
            core::Status::Ok(),
            {}
        };
    }

    return GetRelationshipsResult
    {
        core::Status::Ok(),
        iterator->second
    };
}

GetRelationshipsResult AppendOnlyFileRelationshipStore::GetRelationshipsByTargetContentId(core::ContentId target_content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    const auto iterator = relationships_by_target_content_id_.find(target_content_id);

    if (iterator == relationships_by_target_content_id_.end())
    {
        return GetRelationshipsResult
        {
            core::Status::Ok(),
            {}
        };
    }

    return GetRelationshipsResult
    {
        core::Status::Ok(),
        iterator->second
    };
}

/**
 * @brief Flushes buffered relationship writes to the active segment.
 *
 * This is the explicit batch boundary used by MemoryWriter::Flush().
 * It always drains the write buffer and flushes the output stream, even when
 * flush_on_append is disabled.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileRelationshipStore::Flush()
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
FileStoreStats AppendOnlyFileRelationshipStore::GetStats() const
{
    std::lock_guard<std::mutex> lock(mutex_);

    FileStoreStats stats;
    stats.write_buffer_stats = write_buffer_.GetStats();

    return stats;
}

core::Status AppendOnlyFileRelationshipStore::InitializeDirectory()
{
    std::error_code error_code;
    std::filesystem::create_directories(tenant_directory_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to create tenant directory for relationship store.");
    }

    return core::Status::Ok();
}

core::Status AppendOnlyFileRelationshipStore::LoadExistingSegments()
{
    std::lock_guard<std::mutex> lock(mutex_);

    relationships_by_source_content_id_.clear();
    relationships_by_target_content_id_.clear();

    const std::vector<std::uint64_t> segment_ids = DiscoverRelationshipSegmentIds();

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

core::Status AppendOnlyFileRelationshipStore::OpenOrCreateActiveSegment()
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
            return core::Status(core::StatusCode::InternalError, "Failed to create active relationship segment.");
        }

        const FileHeader file_header = FileFormat::CreateFileHeader(SegmentType::Relationship,
                                                                    active_segment_id_,
                                                                    GetSegmentCreatedAt());

        if (!FileFormat::WriteFileHeader(create_stream, file_header))
        {
            return core::Status(core::StatusCode::InternalError, "Failed to write relationship segment header.");
        }

        create_stream.flush();
        create_stream.close();
    }

    active_output_stream_.open(active_segment_path_, std::ios::binary | std::ios::out | std::ios::app);

    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open active relationship segment for append.");
    }

    std::error_code error_code;
    active_segment_size_bytes_ = std::filesystem::file_size(active_segment_path_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to determine active relationship segment size.");
    }

    return core::Status::Ok();
}

core::Status AppendOnlyFileRelationshipStore::SealAndRotateSegment()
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
        return core::Status(core::StatusCode::InternalError, "Failed to create rotated relationship segment.");
    }

    const FileHeader file_header = FileFormat::CreateFileHeader(SegmentType::Relationship,
                                                                active_segment_id_,
                                                                GetSegmentCreatedAt());

    if (!FileFormat::WriteFileHeader(create_stream, file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to write rotated relationship segment header.");
    }

    create_stream.flush();
    create_stream.close();

    active_output_stream_.open(active_segment_path_, std::ios::binary | std::ios::out | std::ios::app);

    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open rotated relationship segment for append.");
    }

    std::error_code error_code;
    active_segment_size_bytes_ = std::filesystem::file_size(active_segment_path_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to determine rotated relationship segment size.");
    }

    return core::Status::Ok();
}

bool AppendOnlyFileRelationshipStore::ShouldRotateSegment(std::uint64_t additional_bytes) const
{
    return (active_segment_size_bytes_ + additional_bytes) > config_.max_segment_size_bytes;
}

std::filesystem::path AppendOnlyFileRelationshipStore::GetTenantDirectory() const
{
    return config_.root_data_directory / ("tenant_" + tenant_id_);
}

std::filesystem::path AppendOnlyFileRelationshipStore::MakeSegmentPath(std::uint64_t segment_id) const
{
    std::ostringstream file_name;
    file_name << "relationship_segment_"
              << std::setw(6)
              << std::setfill('0')
              << segment_id
              << ".mem";

    return tenant_directory_ / file_name.str();
}

std::vector<std::uint64_t> AppendOnlyFileRelationshipStore::DiscoverRelationshipSegmentIds() const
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

        if (!TryParseRelationshipSegmentId(entry.path().filename().string(), segment_id))
        {
            continue;
        }

        segment_ids.push_back(segment_id);
    }

    std::sort(segment_ids.begin(), segment_ids.end());
    return segment_ids;
}

core::Status AppendOnlyFileRelationshipStore::LoadSegment(const std::filesystem::path& segment_path)
{
    std::ifstream input(segment_path, std::ios::binary);

    if (!input.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open relationship segment during startup load.");
    }

    FileHeader file_header;

    if (!FileFormat::ReadFileHeader(input, file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to read relationship segment file header.");
    }

    if (!FileFormat::IsValidMagicNumber(file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Invalid relationship segment file magic number.");
    }

    if (file_header.segment_type != SegmentType::Relationship)
    {
        return core::Status(core::StatusCode::InternalError, "Segment type mismatch while loading relationship segment.");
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

        if (record_header.record_type != RecordType::Relationship)
        {
            return core::Status(core::StatusCode::InternalError, "Non-relationship record found inside relationship segment.");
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

        core::Relationship relationship;
        core::Status deserialize_status = DeserializeRelationship(payload, relationship);

        if (!deserialize_status.IsOk())
        {
            return deserialize_status;
        }

        IndexRelationship(relationship);
    }

    return core::Status::Ok();
}

/**
 * @brief Appends one serialized relationship record to the active segment.
 *
 * The relationship record entry is serialized into a contiguous byte buffer
 * before being appended through SegmentWriteBuffer. This enables write
 * batching and Phase 2 write-path instrumentation.
 *
 * @param relationship Relationship to append.
 * @return core::Status Append status.
 */
core::Status AppendOnlyFileRelationshipStore::AppendRelationshipToActiveSegment(const core::Relationship& relationship)
{
    std::vector<std::uint8_t> payload;
    core::Status serialization_status = SerializeRelationship(relationship, payload);

    if (!serialization_status.IsOk())
    {
        return serialization_status;
    }

    const RecordHeader record_header = FileFormat::CreateRecordHeader(RecordType::Relationship, payload);

    const std::uint64_t total_bytes_to_append = static_cast<std::uint64_t>(sizeof(RecordType)) +
                                                static_cast<std::uint64_t>(sizeof(std::uint32_t)) +
                                                static_cast<std::uint64_t>(sizeof(std::uint64_t)) +
                                                static_cast<std::uint64_t>(sizeof(std::uint32_t)) +
                                                static_cast<std::uint64_t>(sizeof(std::uint32_t)) +
                                                static_cast<std::uint64_t>(payload.size());

    if (ShouldRotateSegment(total_bytes_to_append))
    {
        core::Status rotate_status = SealAndRotateSegment();

        if (!rotate_status.IsOk())
        {
            return rotate_status;
        }
    }

    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Active relationship segment is not open.");
    }

    // Serialize the complete record entry into one contiguous byte sequence so
    // SegmentWriteBuffer can batch physical writes efficiently.
    std::ostringstream record_entry_stream(std::ios::binary);

    if (!FileFormat::WriteRecordHeader(record_entry_stream, record_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize relationship record header.");
    }

    if (!FileFormat::WritePayload(record_entry_stream, payload))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize relationship record payload.");
    }

    const std::string record_entry_string = record_entry_stream.str();

    const std::vector<std::uint8_t> record_entry_bytes(record_entry_string.begin(), record_entry_string.end());

    if (!write_buffer_.Append(active_output_stream_, record_entry_bytes))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to append relationship record to write buffer.");
    }

    core::Status flush_status = FlushAccordingToConfig();

    if (!flush_status.IsOk())
    {
        return flush_status;
    }

    active_segment_size_bytes_ += total_bytes_to_append;

    return core::Status::Ok();
}

core::Status AppendOnlyFileRelationshipStore::SerializeRelationship(const core::Relationship& relationship,
                                                                    std::vector<std::uint8_t>& payload) const
{
    std::ostringstream output(std::ios::binary);

    if (!FileFormat::WriteValue(output, relationship.source_content_id) ||
        !FileFormat::WriteValue(output, relationship.target_content_id) ||
        !FileFormat::WriteString(output, relationship.relationship_type) ||
        !FileFormat::WriteValue(output, relationship.created_at))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize Relationship.");
    }

    const std::string bytes = output.str();
    payload.assign(bytes.begin(), bytes.end());

    return core::Status::Ok();
}

core::Status AppendOnlyFileRelationshipStore::DeserializeRelationship(const std::vector<std::uint8_t>& payload,
                                                                      core::Relationship& relationship) const
{
    std::string buffer(payload.begin(), payload.end());
    std::istringstream input(buffer, std::ios::binary);

    if (!FileFormat::ReadValue(input, relationship.source_content_id) ||
        !FileFormat::ReadValue(input, relationship.target_content_id) ||
        !FileFormat::ReadString(input, relationship.relationship_type) ||
        !FileFormat::ReadValue(input, relationship.created_at))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to deserialize Relationship.");
    }

    return core::Status::Ok();
}

void AppendOnlyFileRelationshipStore::IndexRelationship(const core::Relationship& relationship)
{
    relationships_by_source_content_id_[relationship.source_content_id].push_back(relationship);
    relationships_by_target_content_id_[relationship.target_content_id].push_back(relationship);
}

/**
 * @brief Applies append-time durability behavior based on store configuration.
 *
 * If both flush_on_append and fsync_on_append are disabled, this method does
 * nothing so SegmentWriteBuffer can batch multiple logical appends.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileRelationshipStore::FlushAccordingToConfig()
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
 * @brief Flushes pending relationship write-buffer bytes into the active output stream.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileRelationshipStore::FlushWriteBufferToStream()
{
    if (!write_buffer_.Flush(active_output_stream_))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to flush write buffer to relationship segment.");
    }

    return core::Status::Ok();
}

/**
 * @brief Flushes the active relationship output stream.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileRelationshipStore::FlushOutputStream()
{
    active_output_stream_.flush();

    if (!active_output_stream_.good())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to flush active relationship segment.");
    }

    return core::Status::Ok();
}

/**
 * @brief Applies fsync to the active relationship segment.
 *
 * @return core::Status Fsync status.
 */
core::Status AppendOnlyFileRelationshipStore::FsyncActiveSegment()
{
    const int native_fd = ::open(active_segment_path_.c_str(), O_RDONLY);

    if (native_fd < 0)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open active relationship segment for fsync.");
    }

    const int sync_result = ::fsync(native_fd);
    const int close_result = ::close(native_fd);

    if (sync_result != 0 || close_result != 0)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to fsync active relationship segment.");
    }

    return core::Status::Ok();
}

}  // namespace storage
}  // namespace memoriadb