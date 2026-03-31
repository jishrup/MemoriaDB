#pragma once

#include <optional>
#include <vector>

#include "src/core/content_record.hpp"
#include "src/core/embedding_record.hpp"
#include "src/core/relationship.hpp"
#include "src/core/status.hpp"
#include "src/core/types.hpp"

namespace memoriadb
{
namespace api
{

/**
 * @brief Result wrapper for fetching a single ContentRecord.
 *
 * This keeps the API explicit and avoids overloading Status with payload.
 */
struct GetContentRecordResult
{
    core::Status status;                            // Operation status.
    std::optional<core::ContentRecord> record;      // Returned content record if found.
};

/**
 * @brief Result wrapper for fetching a single EmbeddingRecord.
 *
 * Embeddings are stored separately from content and may be fetched independently.
 */
struct GetEmbeddingRecordResult
{
    core::Status status;                              // Operation status.
    std::optional<core::EmbeddingRecord> record;      // Returned embedding record if found.
};

/**
 * @brief Result wrapper for fetching multiple EmbeddingRecords.
 *
 * A single ContentRecord may have multiple EmbeddingRecords attached.
 */
struct GetEmbeddingRecordsResult
{
    core::Status status;                              // Operation status.
    std::vector<core::EmbeddingRecord> records;       // Returned embedding records.
};

/**
 * @brief Result wrapper for fetching multiple Relationship records.
 *
 * Relationships may be queried by source or target content identifier.
 */
struct GetRelationshipsResult
{
    core::Status status;                              // Operation status.
    std::vector<core::Relationship> relationships;    // Returned relationship records.
};

/**
 * @brief Abstract storage contract for MemoriaDB Phase 1.
 *
 * MemoryStore is the primary write and lookup interface for logical records
 * and their associated embedding and relationship records.
 *
 * Phase 1 responsibilities:
 * - insert content records
 * - insert embedding records
 * - insert relationship records
 * - fetch content and embedding records by identifier
 * - preserve append only semantics at the API level
 *
 * This interface deliberately does not expose physical storage details.
 * The append only engine implementation can evolve behind this contract.
 */
class MemoryStore
{
public:
    /**
     * @brief Virtual destructor for interface type.
     */
    virtual ~MemoryStore() = default;

    /**
     * @brief Inserts a new content record.
     *
     * Phase 1 follows append only semantics. Updating content should create
     * a new ContentRecord version rather than mutating existing history.
     *
     * @param record Content record to insert.
     * @return core::Status Status of the insert operation.
     */
    virtual core::Status InsertContentRecord(const core::ContentRecord& record) = 0;

    /**
     * @brief Inserts a new embedding record.
     *
     * The embedding record must point to an existing ContentRecord through
     * content_id and must satisfy compatibility and validation checks.
     *
     * @param record Embedding record to insert.
     * @return core::Status Status of the insert operation.
     */
    virtual core::Status InsertEmbeddingRecord(const core::EmbeddingRecord& record) = 0;

    /**
     * @brief Inserts a new relationship record.
     *
     * Relationships are append only in Phase 1 and support lineage,
     * structure, and graph aware retrieval.
     *
     * @param relationship Relationship record to insert.
     * @return core::Status Status of the insert operation.
     */
    virtual core::Status InsertRelationship(const core::Relationship& relationship) = 0;

    /**
     * @brief Fetches a content record by content identifier.
     *
     * @param content_id Identifier of the desired content record.
     * @return GetContentRecordResult Result containing status and optional record.
     */
    virtual GetContentRecordResult GetContentRecord(core::ContentId content_id) const = 0;

    /**
     * @brief Fetches an embedding record by embedding identifier.
     *
     * @param embedding_id Identifier of the desired embedding record.
     * @return GetEmbeddingRecordResult Result containing status and optional record.
     */
    virtual GetEmbeddingRecordResult GetEmbeddingRecord(core::EmbeddingId embedding_id) const = 0;

    /**
     * @brief Fetches all embedding records associated with a content identifier.
     *
     * One logical content object may have multiple embedding views.
     *
     * @param content_id Identifier of the content record.
     * @return GetEmbeddingRecordsResult Result containing status and embedding list.
     */
    virtual GetEmbeddingRecordsResult GetEmbeddingRecordsByContentId(core::ContentId content_id) const = 0;

    /**
     * @brief Fetches relationships originating from the given source content.
     *
     * @param source_content_id Source content identifier.
     * @return GetRelationshipsResult Result containing status and relationship list.
     */
    virtual GetRelationshipsResult GetRelationshipsBySourceContentId(core::ContentId source_content_id) const = 0;

    /**
     * @brief Fetches relationships targeting the given content identifier.
     *
     * @param target_content_id Target content identifier.
     * @return GetRelationshipsResult Result containing status and relationship list.
     */
    virtual GetRelationshipsResult GetRelationshipsByTargetContentId(core::ContentId target_content_id) const = 0;
};

}  // namespace api
}  // namespace memoriadb