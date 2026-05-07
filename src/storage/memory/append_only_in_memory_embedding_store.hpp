#pragma once

#include <cstddef>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "core/embedding_record.hpp"
#include "storage/common/embedding_store.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Append only in memory implementation of EmbeddingStore for Phase 1.
 *
 * This implementation stores embedding records in append order and maintains
 * lightweight in memory indexes for retrieval and exact scan access.
 */
class AppendOnlyInMemoryEmbeddingStore : public EmbeddingStore
{
public:
    /**
     * @brief Constructs an empty append only in memory embedding store.
     */
    AppendOnlyInMemoryEmbeddingStore();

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
     * @brief Fetches all embedding records associated with a content identifier.
     *
     * @param content_id Content identifier.
     * @return GetEmbeddingRecordsResult Result containing status and embedding list.
     */
    GetEmbeddingRecordsResult GetEmbeddingRecordsByContentId(core::ContentId content_id) const override;

    /**
     * @brief Fetches all embedding records.
     *
     * @return GetEmbeddingRecordsResult Result containing status and all embeddings.
     */
    GetEmbeddingRecordsResult GetAllEmbeddingRecords() const override;

    /**
    * @brief Flushes pending writes.
    *
    * In-memory stores have no disk buffer, so this is a no-op.
    *
    * @return core::Status Always OK.
    */
    core::Status Flush() override;

private:
    mutable std::mutex mutex_;                                                          // Protects append and lookup indexes.
    std::vector<core::EmbeddingRecord> records_;                                        // Append only embedding storage.
    std::unordered_map<core::EmbeddingId, std::size_t> id_to_index_;                    // Maps embedding id to record index.
    std::unordered_map<core::ContentId, std::vector<std::size_t>> content_to_indices_;  // Maps content id to embedding record indices.
};

}  // namespace storage
}  // namespace memoriadb