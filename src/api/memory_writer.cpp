#include "api/memory_writer.hpp"

namespace memoriadb
{
namespace api
{

/**
 * @brief Constructs a MemoryWriter over storage interfaces.
 *
 * @param content_store Content storage interface.
 * @param embedding_store Embedding storage interface.
 * @param relationship_store Relationship storage interface.
 * @param id_generator Identifier generator.
 */
MemoryWriter::MemoryWriter(storage::ContentStore& content_store,
                           storage::EmbeddingStore& embedding_store,
                           storage::RelationshipStore& relationship_store,
                           AtomicIdGenerator& id_generator)
                           : content_store_(content_store),
                             embedding_store_(embedding_store),
                             relationship_store_(relationship_store),
                             id_generator_(id_generator)
{
}

/**
 * @brief Appends a content record through the configured content store.
 *
 * Assigns content_id when the caller has not provided one.
 *
 * @param record Content record to append.
 * @return core::Status Write status.
 */
core::Status MemoryWriter::AppendContentRecord(core::ContentRecord& record)
{
    // Public API convenience: allow caller to leave id assignment to MemoriaDB.
    if (record.content_id == 0)
    {
        record.content_id = id_generator_.NextContentId();
    }

    return content_store_.AppendContentRecord(record);
}

/**
 * @brief Appends an embedding record through the configured embedding store.
 *
 * Assigns embedding_id when the caller has not provided one.
 *
 * @param record Embedding record to append.
 * @return core::Status Write status.
 */
core::Status MemoryWriter::AppendEmbeddingRecord(core::EmbeddingRecord& record)
{
    // Public API convenience: allow caller to leave id assignment to MemoriaDB.
    if (record.embedding_id == 0)
    {
        record.embedding_id = id_generator_.NextEmbeddingId();
    }

    return embedding_store_.AppendEmbeddingRecord(record);
}

/**
 * @brief Appends a relationship through the configured relationship store.
 *
 * @param relationship Relationship to append.
 * @return core::Status Write status.
 */
core::Status MemoryWriter::AppendRelationship(const core::Relationship& relationship)
{
    return relationship_store_.AppendRelationship(relationship);
}

/**
 * @brief Flushes content, embedding, and relationship stores.
 *
 * Flush order is:
 * 1. content store
 * 2. embedding store
 * 3. relationship store
 *
 * This keeps write batching explicit without forcing every append to flush.
 *
 * @return core::Status Flush status.
 */
core::Status MemoryWriter::Flush()
{
    core::Status content_status = content_store_.Flush();

    if (!content_status.IsOk())
    {
        return content_status;
    }

    core::Status embedding_status = embedding_store_.Flush();

    if (!embedding_status.IsOk())
    {
        return embedding_status;
    }

    core::Status relationship_status = relationship_store_.Flush();

    if (!relationship_status.IsOk())
    {
        return relationship_status;
    }

    return core::Status::Ok();
}

}  // namespace api
}  // namespace memoriadb