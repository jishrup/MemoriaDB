#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/content_record.hpp"
#include "storage/common/content_store.hpp"
#include "storage/disk/file_store_config.hpp"
#include "storage/disk/file_store_stats.hpp"
#include "storage/disk/segment_write_buffer.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Append-only file-backed implementation of ContentStore for Phase 1.5.
 *
 * This store persists ContentRecord entries into append-only segment files while
 * rebuilding in-memory lookup structures on startup.
 *
 * Phase 1.5 behavior:
 * - append-only writes
 * - no in-place updates
 * - startup scan rebuilds indexes
 * - tenant-level physical partitioning
 * - config-driven buffering and durability
 * - no compaction
 *
 * The logical ContentStore contract remains unchanged.
 */
class AppendOnlyFileContentStore : public ContentStore
{
public:
    /**
     * @brief Constructs a file-backed append-only content store for one tenant.
     *
     * The constructor:
     * - ensures the tenant directory exists
     * - loads existing content segments if present
     * - rebuilds in-memory indexes
     * - creates an active content segment if none exists
     *
     * @param tenant_id Tenant identifier used for physical partitioning.
     * @param config File store configuration.
     */
    AppendOnlyFileContentStore(const core::TenantId& tenant_id, const FileStoreConfig& config);

    /*
    * Destructor
    */
    ~AppendOnlyFileContentStore() override;

    /**
     * @brief Appends a new content record.
     *
     * The record is validated, serialized, and appended to the active content
     * segment. In-memory indexes are updated only after the append succeeds.
     *
     * @param record Content record to append.
     * @return core::Status Append operation status.
     */
    core::Status AppendContentRecord(const core::ContentRecord& record) override;

    /**
     * @brief Fetches a content record by content identifier.
     *
     * @param content_id Content identifier.
     * @return GetContentRecordResult Result containing status and optional record.
     */
    GetContentRecordResult GetContentRecordById(core::ContentId content_id) const override;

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
    GetContentRecordResult GetLatestContentRecordByExternalObjectId(const core::TenantId& tenant_id,
                                                                    const core::AppId& app_id,
                                                                    const core::AgentId& agent_id,
                                                                    const core::UserId& user_id,
                                                                    const core::SessionId& session_id,
                                                                    const core::ExternalObjectId& external_object_id) const override;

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
     * @brief Loads all existing content segments and rebuilds indexes.
     *
     * @return core::Status Load status.
     */
    core::Status LoadExistingSegments();

    /**
     * @brief Opens or creates the active content segment for append operations.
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
     * @brief Returns the full path for a content segment id.
     *
     * @param segment_id Segment identifier.
     * @return std::filesystem::path Segment file path.
     */
    std::filesystem::path MakeSegmentPath(std::uint64_t segment_id) const;

    /**
     * @brief Returns all discovered content segment ids sorted in ascending order.
     *
     * @return std::vector<std::uint64_t> Sorted content segment ids.
     */
    std::vector<std::uint64_t> DiscoverContentSegmentIds() const;

    /**
     * @brief Loads one content segment and rebuilds indexes from it.
     *
     * @param segment_path Segment file path.
     * @return core::Status Load status.
     */
    core::Status LoadSegment(const std::filesystem::path& segment_path);

    /**
     * @brief Appends one serialized record entry to the active content segment.
     *
     * @param record Content record to append.
     * @return core::Status Append status.
     */
    core::Status AppendRecordToActiveSegment(const core::ContentRecord& record);

    /**
     * @brief Serializes a ContentRecord into payload bytes.
     *
     * @param record Content record to serialize.
     * @param payload Destination payload bytes.
     * @return core::Status Serialization status.
     */
    core::Status SerializeContentRecord(const core::ContentRecord& record,
                                        std::vector<std::uint8_t>& payload) const;

    /**
     * @brief Deserializes a ContentRecord from payload bytes.
     *
     * @param payload Serialized payload bytes.
     * @param record Destination content record.
     * @return core::Status Deserialization status.
     */
    core::Status DeserializeContentRecord(const std::vector<std::uint8_t>& payload,
                                          core::ContentRecord& record) const;

    /**
     * @brief Updates in-memory indexes after a successful append or load.
     *
     * @param record Content record to index.
     */
    void IndexRecord(const core::ContentRecord& record);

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
    static std::string MakeScopedExternalKey(const core::TenantId& tenant_id,
                                             const core::AppId& app_id,
                                             const core::AgentId& agent_id,
                                             const core::UserId& user_id,
                                             const core::SessionId& session_id,
                                             const core::ExternalObjectId& external_object_id);

    /**
     * @brief Flushes the active output stream according to configured durability behavior.
     *
     * Phase 1.5 supports stream flush and reserves fsync configuration for the
     * next storage step.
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

    mutable std::mutex mutex_;                                                // Protects append path and in-memory indexes.

    core::TenantId tenant_id_;                                                // Tenant id for physical partitioning.
    FileStoreConfig config_;                                                  // File store configuration.
    std::filesystem::path tenant_directory_;                                  // Tenant-specific persistent storage directory.
    std::filesystem::path active_segment_path_;                               // Current writable content segment path.

    std::uint64_t active_segment_id_ {0};                                     // Current writable segment id.
    std::uint64_t active_segment_size_bytes_ {0};                             // Current segment size in bytes.

    std::ofstream active_output_stream_;                                      // Writable append stream for active segment.

    std::unordered_map<core::ContentId, core::ContentRecord> records_by_id_;  // In-memory content lookup.
    std::unordered_map<std::string, core::ContentId> latest_external_lookup_; // Latest scoped external object mapping.
    SegmentWriteBuffer write_buffer_;                                         // Buffers serialized record entries before writing to the active segment.
};

}  // namespace storage
}  // namespace memoriadb