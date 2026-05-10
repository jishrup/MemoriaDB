#include "storage/disk/append_only_file_embedding_store.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <ios>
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
 * @return std::uint64_t Segment creation timestamp placeholder.
 */
std::uint64_t GetSegmentCreatedAt()
{
    return 0;
}

/**
 * @brief Extracts an embedding segment id from a file name.
 *
 * Expected format:
 * embedding_segment_<id>.mem
 *
 * @param file_name File name to parse.
 * @param segment_id Destination segment id.
 * @return true If parsing succeeded.
 * @return false Otherwise.
 */
bool TryParseEmbeddingSegmentId(const std::string& file_name, std::uint64_t& segment_id)
{
    const std::string prefix = "embedding_segment_";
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
 * @brief Constructs a file-backed append-only embedding store for one tenant.
 *
 * @param tenant_id Tenant identifier used for physical partitioning.
 * @param config File store configuration.
 */
AppendOnlyFileEmbeddingStore::AppendOnlyFileEmbeddingStore(const core::TenantId& tenant_id,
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
                                                             records_by_content_id_(),
                                                             write_buffer_(config.write_buffer_size_bytes)
{
    InitializeDirectory();
    LoadExistingSegments();
    OpenOrCreateActiveSegment();
}

/** 
* @brief Flushes the active write buffer
*/
AppendOnlyFileEmbeddingStore::~AppendOnlyFileEmbeddingStore()
{
    if (active_output_stream_.is_open())
    {
        write_buffer_.Flush(active_output_stream_);
        active_output_stream_.flush();
        active_output_stream_.close();
    }
}

/**
 * @brief Appends a new embedding record.
 *
 * @param record Embedding record to append.
 * @return core::Status Append operation status.
 */
core::Status AppendOnlyFileEmbeddingStore::AppendEmbeddingRecord(const core::EmbeddingRecord& record)
{
    core::Status validation_status = core::Validation::ValidateEmbeddingRecord(record);

    if (!validation_status.IsOk())
    {
        return validation_status;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    if (records_by_id_.find(record.embedding_id) != records_by_id_.end())
    {
        return core::Status(core::StatusCode::AlreadyExists, "EmbeddingRecord with the given embedding_id already exists.");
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
 * @brief Fetches an embedding record by embedding identifier.
 *
 * @param embedding_id Embedding identifier.
 * @return GetEmbeddingRecordResult Result containing status and optional record.
 */
GetEmbeddingRecordResult AppendOnlyFileEmbeddingStore::GetEmbeddingRecordById(core::EmbeddingId embedding_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    const auto iterator = records_by_id_.find(embedding_id);

    if (iterator == records_by_id_.end())
    {
        return GetEmbeddingRecordResult
        {
            core::Status(core::StatusCode::NotFound, "EmbeddingRecord not found."),
            std::nullopt
        };
    }

    return GetEmbeddingRecordResult
    {
        core::Status::Ok(),
        iterator->second
    };
}

/**
 * @brief Fetches all embedding records for a content identifier.
 *
 * @param content_id Content identifier.
 * @return GetEmbeddingRecordsResult Result containing status and records.
 */
GetEmbeddingRecordsResult AppendOnlyFileEmbeddingStore::GetEmbeddingRecordsByContentId(core::ContentId content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    const auto iterator = records_by_content_id_.find(content_id);

    if (iterator == records_by_content_id_.end())
    {
        return GetEmbeddingRecordsResult
        {
            core::Status::Ok(),
            {}
        };
    }

    return GetEmbeddingRecordsResult
    {
        core::Status::Ok(),
        iterator->second
    };
}

/**
 * @brief Fetches all embedding records in this store.
 *
 * @return GetEmbeddingRecordsResult Result containing status and records.
 */
GetEmbeddingRecordsResult AppendOnlyFileEmbeddingStore::GetAllEmbeddingRecords() const
{
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<core::EmbeddingRecord> all_records;
    all_records.reserve(records_by_id_.size());

    for (const auto& entry : records_by_id_)
    {
        all_records.push_back(entry.second);
    }

    return GetEmbeddingRecordsResult
    {
        core::Status::Ok(),
        std::move(all_records)
    };
}

/**
 * @brief Flushes buffered embedding writes to the active segment.
 *
 * This is the explicit batch boundary used by MemoryWriter::Flush().
 * It always drains the write buffer and flushes the output stream, even when
 * flush_on_append is disabled.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileEmbeddingStore::Flush()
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
FileStoreStats AppendOnlyFileEmbeddingStore::GetStats() const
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
core::Status AppendOnlyFileEmbeddingStore::InitializeDirectory()
{
    std::error_code error_code;
    std::filesystem::create_directories(tenant_directory_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to create tenant directory for embedding store.");
    }

    return core::Status::Ok();
}

/**
 * @brief Loads all existing embedding segments and rebuilds indexes.
 *
 * @return core::Status Load status.
 */
core::Status AppendOnlyFileEmbeddingStore::LoadExistingSegments()
{
    std::lock_guard<std::mutex> lock(mutex_);

    records_by_id_.clear();
    records_by_content_id_.clear();

    const std::vector<std::uint64_t> segment_ids = DiscoverEmbeddingSegmentIds();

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
 * @brief Opens or creates the active embedding segment for append operations.
 *
 * @return core::Status Open status.
 */
core::Status AppendOnlyFileEmbeddingStore::OpenOrCreateActiveSegment()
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
            return core::Status(core::StatusCode::InternalError, "Failed to create active embedding segment.");
        }

        const FileHeader file_header = FileFormat::CreateFileHeader(SegmentType::Embedding, active_segment_id_, GetSegmentCreatedAt());

        if (!FileFormat::WriteFileHeader(create_stream, file_header))
        {
            return core::Status(core::StatusCode::InternalError, "Failed to write embedding segment header.");
        }

        create_stream.flush();
        create_stream.close();
    }

    active_output_stream_.open(active_segment_path_, std::ios::binary | std::ios::out | std::ios::app);

    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open active embedding segment for append.");
    }

    std::error_code error_code;
    active_segment_size_bytes_ = std::filesystem::file_size(active_segment_path_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to determine active embedding segment size.");
    }

    return core::Status::Ok();
}

/**
 * @brief Seals the current segment logically and creates a new active segment.
 *
 * @return core::Status Rotation status.
 */
core::Status AppendOnlyFileEmbeddingStore::SealAndRotateSegment()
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
        return core::Status(core::StatusCode::InternalError, "Failed to create rotated embedding segment.");
    }

    const FileHeader file_header = FileFormat::CreateFileHeader(SegmentType::Embedding, active_segment_id_, GetSegmentCreatedAt());

    if (!FileFormat::WriteFileHeader(create_stream, file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to write rotated embedding segment header.");
    }

    create_stream.flush();
    create_stream.close();

    active_output_stream_.open(active_segment_path_, std::ios::binary | std::ios::out | std::ios::app);

    if (!active_output_stream_.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open rotated embedding segment for append.");
    }

    std::error_code error_code;
    active_segment_size_bytes_ = std::filesystem::file_size(active_segment_path_, error_code);

    if (error_code)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to determine rotated embedding segment size.");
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
bool AppendOnlyFileEmbeddingStore::ShouldRotateSegment(std::uint64_t additional_bytes) const
{
    return (active_segment_size_bytes_ + additional_bytes) > config_.max_segment_size_bytes;
}

/**
 * @brief Returns the tenant directory path.
 *
 * @return std::filesystem::path Tenant-scoped storage directory.
 */
std::filesystem::path AppendOnlyFileEmbeddingStore::GetTenantDirectory() const
{
    return config_.root_data_directory / ("tenant_" + tenant_id_);
}

/**
 * @brief Returns the full path for an embedding segment id.
 *
 * @param segment_id Segment identifier.
 * @return std::filesystem::path Segment file path.
 */
std::filesystem::path AppendOnlyFileEmbeddingStore::MakeSegmentPath(std::uint64_t segment_id) const
{
    std::ostringstream file_name;
    file_name << "embedding_segment_"
              << std::setw(6)
              << std::setfill('0')
              << segment_id
              << ".mem";

    return tenant_directory_ / file_name.str();
}

/**
 * @brief Returns all discovered embedding segment ids sorted in ascending order.
 *
 * @return std::vector<std::uint64_t> Sorted embedding segment ids.
 */
std::vector<std::uint64_t> AppendOnlyFileEmbeddingStore::DiscoverEmbeddingSegmentIds() const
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

        if (!TryParseEmbeddingSegmentId(entry.path().filename().string(), segment_id))
        {
            continue;
        }

        segment_ids.push_back(segment_id);
    }

    std::sort(segment_ids.begin(), segment_ids.end());
    return segment_ids;
}

/**
 * @brief Loads one embedding segment and rebuilds indexes from it.
 *
 * @param segment_path Segment file path.
 * @return core::Status Load status.
 */
core::Status AppendOnlyFileEmbeddingStore::LoadSegment(const std::filesystem::path& segment_path)
{
    std::ifstream input(segment_path, std::ios::binary);

    if (!input.is_open())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open embedding segment during startup load.");
    }

    FileHeader file_header;

    if (!FileFormat::ReadFileHeader(input, file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to read embedding segment file header.");
    }

    if (!FileFormat::IsValidMagicNumber(file_header))
    {
        return core::Status(core::StatusCode::InternalError, "Invalid embedding segment file magic number.");
    }

    if (file_header.segment_type != SegmentType::Embedding)
    {
        return core::Status(core::StatusCode::InternalError, "Segment type mismatch while loading embedding segment.");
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

        if (record_header.record_type != RecordType::Embedding)
        {
            return core::Status(core::StatusCode::InternalError, "Non-embedding record found inside embedding segment.");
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

        core::EmbeddingRecord record;
        core::Status deserialize_status = DeserializeEmbeddingRecord(payload, record);

        if (!deserialize_status.IsOk())
        {
            return deserialize_status;
        }

        IndexRecord(record);
    }

    return core::Status::Ok();
}

/**
 * @brief Appends one serialized record entry to the active embedding segment.
 *
 * @param record Embedding record to append.
 * @return core::Status Append status.
 */
core::Status AppendOnlyFileEmbeddingStore::AppendRecordToActiveSegment(const core::EmbeddingRecord& record)
{
    std::vector<std::uint8_t> payload;
    core::Status serialization_status = SerializeEmbeddingRecord(record, payload);

    if (!serialization_status.IsOk())
    {
        return serialization_status;
    }

    const RecordHeader record_header = FileFormat::CreateRecordHeader(RecordType::Embedding, payload);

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
        return core::Status(core::StatusCode::InternalError, "Active embedding segment is not open.");
    }

    std::ostringstream record_entry_stream(std::ios::binary);

    if (!FileFormat::WriteRecordHeader(record_entry_stream, record_header))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize embedding record header.");
    }

    if (!FileFormat::WritePayload(record_entry_stream, payload))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize embedding record payload.");
    }

    const std::string record_entry_string = record_entry_stream.str();

    const std::vector<std::uint8_t> record_entry_bytes(record_entry_string.begin(), record_entry_string.end());

    if (!write_buffer_.Append(active_output_stream_, record_entry_bytes))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to append embedding record to write buffer.");
    }

    core::Status flush_status = FlushAccordingToConfig();

    if (!flush_status.IsOk())
    {
        return flush_status;
    }

    active_segment_size_bytes_ += total_bytes_to_append;
    return core::Status::Ok();
}

/**
 * @brief Serializes an EmbeddingRecord into payload bytes.
 *
 * @param record Embedding record to serialize.
 * @param payload Destination payload bytes.
 * @return core::Status Serialization status.
 */
core::Status AppendOnlyFileEmbeddingStore::SerializeEmbeddingRecord(const core::EmbeddingRecord& record,
                                                                    std::vector<std::uint8_t>& payload) const
{
    std::ostringstream output(std::ios::binary);

    if (!FileFormat::WriteValue(output, record.embedding_id) ||
        !FileFormat::WriteValue(output, record.content_id) ||
        !FileFormat::WriteString(output, record.embedding_space_id) ||
        !FileFormat::WriteString(output, record.embedding_model) ||
        !FileFormat::WriteValue(output, record.dimension) ||
        !FileFormat::WriteValue(output, record.distance_metric) ||
        !FileFormat::WriteString(output, record.modality_projection) ||
        !FileFormat::WriteString(output, record.source_field))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize EmbeddingRecord header fields.");
    }

    const std::uint32_t vector_length = static_cast<std::uint32_t>(record.vector.size());

    if (!FileFormat::WriteValue(output, vector_length))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize EmbeddingRecord vector length.");
    }

    for (const float value : record.vector)
    {
        if (!FileFormat::WriteValue(output, value))
        {
            return core::Status(core::StatusCode::InternalError, "Failed to serialize EmbeddingRecord vector value.");
        }
    }

    if (!FileFormat::WriteValue(output, record.created_at))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to serialize EmbeddingRecord created_at.");
    }

    const std::string bytes = output.str();
    payload.assign(bytes.begin(), bytes.end());

    return core::Status::Ok();
}

/**
 * @brief Deserializes an EmbeddingRecord from payload bytes.
 *
 * @param payload Serialized payload bytes.
 * @param record Destination embedding record.
 * @return core::Status Deserialization status.
 */
core::Status AppendOnlyFileEmbeddingStore::DeserializeEmbeddingRecord(const std::vector<std::uint8_t>& payload,
                                                                      core::EmbeddingRecord& record) const
{
    std::string buffer(payload.begin(), payload.end());
    std::istringstream input(buffer, std::ios::binary);

    if (!FileFormat::ReadValue(input, record.embedding_id) ||
        !FileFormat::ReadValue(input, record.content_id) ||
        !FileFormat::ReadString(input, record.embedding_space_id) ||
        !FileFormat::ReadString(input, record.embedding_model) ||
        !FileFormat::ReadValue(input, record.dimension) ||
        !FileFormat::ReadValue(input, record.distance_metric) ||
        !FileFormat::ReadString(input, record.modality_projection) ||
        !FileFormat::ReadString(input, record.source_field))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to deserialize EmbeddingRecord header fields.");
    }

    std::uint32_t vector_length = 0;

    if (!FileFormat::ReadValue(input, vector_length))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to deserialize EmbeddingRecord vector length.");
    }

    record.vector.clear();
    record.vector.reserve(vector_length);

    for (std::uint32_t index = 0; index < vector_length; index++)
    {
        float value = 0.0F;

        if (!FileFormat::ReadValue(input, value))
        {
            return core::Status(core::StatusCode::InternalError, "Failed to deserialize EmbeddingRecord vector value.");
        }

        record.vector.push_back(value);
    }

    if (!FileFormat::ReadValue(input, record.created_at))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to deserialize EmbeddingRecord created_at.");
    }

    return core::Status::Ok();
}

/**
 * @brief Updates in-memory indexes after a successful append or load.
 *
 * @param record Embedding record to index.
 */
void AppendOnlyFileEmbeddingStore::IndexRecord(const core::EmbeddingRecord& record)
{
    records_by_id_[record.embedding_id] = record;
    records_by_content_id_[record.content_id].push_back(record);
}

/**
 * @brief Applies append-time durability behavior based on store configuration.
 *
 * If both flush_on_append and fsync_on_append are disabled, this method does
 * nothing so SegmentWriteBuffer can batch multiple logical appends.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileEmbeddingStore::FlushAccordingToConfig()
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
 * @brief Flushes pending embedding write-buffer bytes into the active output stream.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileEmbeddingStore::FlushWriteBufferToStream()
{
    if (!write_buffer_.Flush(active_output_stream_))
    {
        return core::Status(core::StatusCode::InternalError, "Failed to flush write buffer to embedding segment.");
    }

    return core::Status::Ok();
}

/**
 * @brief Flushes the active embedding output stream.
 *
 * @return core::Status Flush status.
 */
core::Status AppendOnlyFileEmbeddingStore::FlushOutputStream()
{
    active_output_stream_.flush();

    if (!active_output_stream_.good())
    {
        return core::Status(core::StatusCode::InternalError, "Failed to flush active embedding segment.");
    }

    return core::Status::Ok();
}

/**
 * @brief Applies fsync to the active embedding segment.
 *
 * @return core::Status Fsync status.
 */
core::Status AppendOnlyFileEmbeddingStore::FsyncActiveSegment()
{
    const int native_fd = ::open(active_segment_path_.c_str(), O_RDONLY);

    if (native_fd < 0)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to open active embedding segment for fsync.");
    }

    const int sync_result = ::fsync(native_fd);
    const int close_result = ::close(native_fd);

    if (sync_result != 0 || close_result != 0)
    {
        return core::Status(core::StatusCode::InternalError, "Failed to fsync active embedding segment.");
    }

    return core::Status::Ok();
}

}  // namespace storage
}  // namespace memoriadbs