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

}  // namespace api
}  // namespace memoriadb