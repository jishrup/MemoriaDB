#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/embedding_record.hpp"
#include "storage/common/embedding_store.hpp"
#include "storage/disk/byte_buffer_reader.hpp"
#include "storage/disk/byte_buffer_writer.hpp"
#include "storage/disk/file_store_config.hpp"
#include "storage/disk/file_store_stats.hpp"
#include "storage/disk/segment_write_buffer.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Append-only file-backed implementation of EmbeddingStore for Phase 1.5.
 *
 * This store persists EmbeddingRecord entries into append-only segment files while
 * rebuilding in-memory lookup structures on startup.
 *
 * Phase 1.5 behavior:
 * - append-only writes
 * - no in-place updates
 * - startup scan rebuilds indexes
 * - tenant-level physical partitioning
 * - config-driven buffering and durability
 * - no compaction
 */
class AppendOnlyFileEmbeddingStore : public EmbeddingStore
{
public:
    /**
     * @brief Constructs a file-backed append-only embedding store for one tenant.
     *
     * @param tenant_id Tenant identifier used for physical partitioning.
     * @param config File store configuration.
     */
    AppendOnlyFileEmbeddingStore(const core::TenantId& tenant_id, const FileStoreConfig& config);

    /*
    * Destructor
    */
    ~AppendOnlyFileEmbeddingStore() override;

    /**
     * @brief Appends a new embedding record.
     *
     * @param record Embedding record to append.
     * @return core::Status Append operation status.
     */
    core::Status AppendEmbeddingRecord(const core::EmbeddingRecord& record) override;

    /**
     * @brief Fetches an embedding record by embedding identifier.
     *
     * @param embedding_id Embedding identifier.
     * @return GetEmbeddingRecordResult Result containing status and optional record.
     */
    GetEmbeddingRecordResult GetEmbeddingRecordById(core::EmbeddingId embedding_id) const override;

    /**
     * @brief Fetches all embedding records for a content identifier.
     *
     * @param content_id Content identifier.
     * @return GetEmbeddingRecordsResult Result containing status and records.
     */
    GetEmbeddingRecordsResult GetEmbeddingRecordsByContentId(core::ContentId content_id) const override;

    /**
     * @brief Fetches all embedding records in this store.
     *
     * @return GetEmbeddingRecordsResult Result containing status and records.
     */
    GetEmbeddingRecordsResult GetAllEmbeddingRecords() const override;

    /**
    * @brief Flushes buffered writes to the active segment.
    *
    * This gives higher layers an explicit batch boundary when
    * flush_on_append is disabled.
    *
    * @return core::Status Flush status.
    */
    core::Status Flush() override;

    /**
    * @brief Returns runtime statistics for the file-backed content store.
    *
    * @return FileStoreStats Current store statistics.
    */
    FileStoreStats GetStats() const;

private:
    /**
     * @brief Ensures the tenant directory exists.
     *
     * @return core::Status Directory initialization status.
     */
    core::Status InitializeDirectory();

    /**
     * @brief Loads all existing embedding segments and rebuilds indexes.
     *
     * @return core::Status Load status.
     */
    core::Status LoadExistingSegments();

    /**
     * @brief Opens or creates the active embedding segment for append operations.
     *
     * @return core::Status Open status.
     */
    core::Status OpenOrCreateActiveSegment();

    /**
     * @brief Seals the current segment logically and creates a new active segment.
     *
     * @return core::Status Rotation status.
     */
    core::Status SealAndRotateSegment();

    /**
     * @brief Returns true if the active segment should be rotated before appending.
     *
     * @param additional_bytes Bytes that would be appended.
     * @return true If rotation is required.
     * @return false Otherwise.
     */
    bool ShouldRotateSegment(std::uint64_t additional_bytes) const;

    /**
     * @brief Returns the tenant directory path.
     *
     * @return std::filesystem::path Tenant-scoped storage directory.
     */
    std::filesystem::path GetTenantDirectory() const;

    /**
     * @brief Returns the full path for an embedding segment id.
     *
     * @param segment_id Segment identifier.
     * @return std::filesystem::path Segment file path.
     */
    std::filesystem::path MakeSegmentPath(std::uint64_t segment_id) const;

    /**
     * @brief Returns all discovered embedding segment ids sorted in ascending order.
     *
     * @return std::vector<std::uint64_t> Sorted embedding segment ids.
     */
    std::vector<std::uint64_t> DiscoverEmbeddingSegmentIds() const;

    /**
     * @brief Loads one embedding segment and rebuilds indexes from it.
     *
     * @param segment_path Segment file path.
     * @return core::Status Load status.
     */
    core::Status LoadSegment(const std::filesystem::path& segment_path);

    /**
     * @brief Appends one serialized record entry to the active embedding segment.
     *
     * @param record Embedding record to append.
     * @return core::Status Append status.
     */
    core::Status AppendRecordToActiveSegment(const core::EmbeddingRecord& record);

    /**
     * @brief Serializes an EmbeddingRecord into payload bytes.
     *
     * @param record Embedding record to serialize.
     * @param payload Destination payload bytes.
     * @return core::Status Serialization status.
     */
    core::Status SerializeEmbeddingRecord(const core::EmbeddingRecord& record,
                                          std::vector<std::uint8_t>& payload) const;

    /**
     * @brief Deserializes an EmbeddingRecord from payload bytes.
     *
     * @param payload Serialized payload bytes.
     * @param record Destination embedding record.
     * @return core::Status Deserialization status.
     */
    core::Status DeserializeEmbeddingRecord(const std::vector<std::uint8_t>& payload,
                                            core::EmbeddingRecord& record) const;

    /**
     * @brief Updates in-memory indexes after a successful append or load.
     *
     * @param record Embedding record to index.
     */
    void IndexRecord(const core::EmbeddingRecord& record);

    /**
     * @brief Flushes the active output stream according to configured durability behavior.
     *
     * @return core::Status Flush status.
     */
    core::Status FlushAccordingToConfig();

    /**
    * @brief Flushes pending write-buffer bytes into the active output stream.
    *
    * This only drains SegmentWriteBuffer into the stream. It does not apply
    * std::ostream::flush or fsync durability policy.
    *
    * @return core::Status Flush status.
    */
    core::Status FlushWriteBufferToStream();

    /**
    * @brief Flushes the active output stream to the operating system.
    *
    * @return core::Status Flush status.
    */
    core::Status FlushOutputStream();

    /**
    * @brief Applies fsync to the active segment file.
    *
    * @return core::Status Fsync status.
    */
    core::Status FsyncActiveSegment();

    mutable std::mutex mutex_;                                                                      // Protects append path and in-memory indexes.

    core::TenantId tenant_id_;                                                                      // Tenant id for physical partitioning of persistent storage.
    FileStoreConfig config_;                                                                        // File store configuration controlling segment sizing and durability behavior.
    std::filesystem::path tenant_directory_;                                                        // Tenant-specific persistent storage directory.
    std::filesystem::path active_segment_path_;                                                     // Full path of the current writable embedding segment.

    std::uint64_t active_segment_id_ {0};                                                           // Identifier of the current writable embedding segment.
    std::uint64_t active_segment_size_bytes_ {0};                                                   // Current size of the active segment in bytes.

    std::ofstream active_output_stream_;                                                            // Append stream for the current writable embedding segment.

    std::unordered_map<core::EmbeddingId, core::EmbeddingRecord> records_by_id_;                    // In-memory lookup from embedding_id to EmbeddingRecord.
    std::unordered_map<core::ContentId, std::vector<core::EmbeddingRecord>> records_by_content_id_; // In-memory lookup from content_id to all linked embeddings.

    SegmentWriteBuffer write_buffer_;                                                               // Buffers serialized record entries before writing to the active segment.
};

}  // namespace storage
}  // namespace memoriadb