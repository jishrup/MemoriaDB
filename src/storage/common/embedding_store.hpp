#pragma once

#include <optional>
#include <vector>

#include "core/embedding_record.hpp"
#include "core/status.hpp"
#include "core/types.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Result wrapper for fetching a single embedding record.
 */
struct GetEmbeddingRecordResult
{
    core::Status status;                              // Operation status.
    std::optional<core::EmbeddingRecord> record;      // Returned embedding record if found.
};

/**
 * @brief Result wrapper for fetching multiple embedding records.
 */
struct GetEmbeddingRecordsResult
{
    core::Status status;                              // Operation status.
    std::vector<core::EmbeddingRecord> records;       // Returned embedding records.
};

/**
 * @brief Abstract append only embedding storage contract for Phase 1.
 *
 * EmbeddingStore is responsible for storing and retrieving vector embeddings.
 * One content object may have multiple embedding records.
 *
 * Phase 1 expectations:
 * - append only embedding insertion
 * - lookup by embedding identifier
 * - lookup by content identifier
 * - full scan access for exact baseline retrieval
 */
class EmbeddingStore
{
public:
    /**
     * @brief Virtual destructor for interface type.
     */
    virtual ~EmbeddingStore() = default;

    /**
     * @brief Appends a new embedding record.
     *
     * Embedding writes are append only in Phase 1.
     *
     * @param record Embedding record to append.
     * @return core::Status Append operation status.
     */
    virtual core::Status AppendEmbeddingRecord(const core::EmbeddingRecord& record) = 0;

    /**
     * @brief Fetches an embedding record by embedding identifier.
     *
     * @param embedding_id Embedding identifier.
     * @return GetEmbeddingRecordResult Result containing status and optional record.
     */
    virtual GetEmbeddingRecordResult GetEmbeddingRecordById(core::EmbeddingId embedding_id) const = 0;

    /**
     * @brief Fetches all embedding records associated with a content identifier.
     *
     * @param content_id Content identifier.
     * @return GetEmbeddingRecordsResult Result containing status and embedding list.
     */
    virtual GetEmbeddingRecordsResult GetEmbeddingRecordsByContentId(core::ContentId content_id) const = 0;

    /**
     * @brief Fetches all embedding records.
     *
     * This is mainly intended for the Phase 1 exact scan baseline.
     *
     * @return GetEmbeddingRecordsResult Result containing status and all embeddings.
     */
    virtual GetEmbeddingRecordsResult GetAllEmbeddingRecords() const = 0;

    /**
    * @brief Flushes any buffered writes owned by this store.
    *
    * In-memory stores may implement this as a no-op.
    * File-backed stores flush pending write-buffer data to the active segment.
    *
    * @return core::Status Flush status.
    */
    virtual core::Status Flush() = 0;
};

}  // namespace storage
}  // namespace memoriadb