#include "storage/memory/append_only_in_memory_embedding_store.hpp"

#include "core/validation.hpp"

namespace memoriadb
{
namespace storage
{

/**
 * @brief Constructs an empty append only in memory embedding store.
 */
AppendOnlyInMemoryEmbeddingStore::AppendOnlyInMemoryEmbeddingStore() : mutex_(),
                                                                       records_(),
                                                                       id_to_index_(),
                                                                       content_to_indices_()
{
}

/**
 * @brief Appends a new embedding record.
 *
 * @param record Embedding record to append.
 * @return core::Status Append operation status.
 */
core::Status AppendOnlyInMemoryEmbeddingStore::AppendEmbeddingRecord(const core::EmbeddingRecord& record)
{
    // Validate record before insertion.
    core::Status validation_status = core::Validation::ValidateEmbeddingRecord(record);

    // Return immediately if validation fails.
    if (!validation_status.IsOk())
    {
        return validation_status;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    // Reject duplicate embedding ids because the direct index assumes uniqueness.
    if (id_to_index_.find(record.embedding_id) != id_to_index_.end())
    {
        return core::Status(core::StatusCode::AlreadyExists, "EmbeddingRecord with the given embedding_id already exists.");
    }

    // Append to the append only vector.
    records_.push_back(record);

    // Index by embedding id for direct lookup.
    const std::size_t record_index = records_.size() - 1;
    id_to_index_[record.embedding_id] = record_index;

    // Index by content id because one content object can have multiple embeddings.
    content_to_indices_[record.content_id].push_back(record_index);

    // Append successful.
    return core::Status::Ok();
}

/**
 * @brief Fetches an embedding record by embedding identifier.
 *
 * @param embedding_id Embedding identifier.
 * @return GetEmbeddingRecordResult Result containing status and optional record.
 */
GetEmbeddingRecordResult AppendOnlyInMemoryEmbeddingStore::GetEmbeddingRecordById(core::EmbeddingId embedding_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    const auto iterator = id_to_index_.find(embedding_id);

    // Return not found if the embedding id is unknown.
    if (iterator == id_to_index_.end())
    {
        return GetEmbeddingRecordResult
        {
            core::Status(core::StatusCode::NotFound, "EmbeddingRecord not found."),
            std::nullopt
        };
    }

    // Return a copy of the stored embedding.
    return GetEmbeddingRecordResult
    {
        core::Status::Ok(),
        records_[iterator->second]
    };
}

/**
 * @brief Fetches all embedding records associated with a content identifier.
 *
 * @param content_id Content identifier.
 * @return GetEmbeddingRecordsResult Result containing status and embedding list.
 */
GetEmbeddingRecordsResult AppendOnlyInMemoryEmbeddingStore::GetEmbeddingRecordsByContentId(core::ContentId content_id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    GetEmbeddingRecordsResult result;
    result.status = core::Status::Ok();

    const auto iterator = content_to_indices_.find(content_id);

    // Return not found when there are no embeddings for the content object.
    if (iterator == content_to_indices_.end())
    {
        result.status = core::Status(core::StatusCode::NotFound, "No EmbeddingRecords found for the given content_id.");
        return result;
    }

    // Copy all associated embeddings in append order.
    for (const std::size_t record_index : iterator->second)
    {
        result.records.push_back(records_[record_index]);
    }

    return result;
}

/**
 * @brief Fetches all embedding records.
 *
 * @return GetEmbeddingRecordsResult Result containing status and all embeddings.
 */
GetEmbeddingRecordsResult AppendOnlyInMemoryEmbeddingStore::GetAllEmbeddingRecords() const
{
    std::lock_guard<std::mutex> lock(mutex_);

    // Return the full append ordered embedding list.
    // This supports exact baseline scanning in Phase 1.
    return GetEmbeddingRecordsResult
    {
        core::Status::Ok(),
        records_
    };
}

/**
* @brief Flushes pending writes.
*
* In-memory stores have no disk buffer, so this is a no-op.
*
* @return core::Status Always OK.
*/
core::Status AppendOnlyInMemoryEmbeddingStore::Flush()
{
    return core::Status::Ok();
}

}  // namespace storage
}  // namespace memoriadb