#include "query/vector_block_builder.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Builds a contiguous vector block from embedding records.
 *
 * @param embeddings Source embedding records.
 * @return VectorBlock Contiguous vector block.
 */
VectorBlock VectorBlockBuilder::Build(const std::vector<core::EmbeddingRecord>& embeddings)
{
    VectorBlock block;

    if (embeddings.empty())
    {
        return block;
    }

    block.dimension = embeddings[0].dimension;
    block.vector_count = embeddings.size();

    block.embedding_ids.reserve(embeddings.size());
    block.content_ids.reserve(embeddings.size());

    block.vector_data.reserve(static_cast<std::size_t>(block.dimension) * embeddings.size());

    for (const core::EmbeddingRecord& embedding : embeddings)
    {
        block.embedding_ids.push_back(embedding.embedding_id);
        block.content_ids.push_back(embedding.content_id);

        block.vector_data.insert(block.vector_data.end(), embedding.vector.begin(), embedding.vector.end());
    }

    return block;
}

}  // namespace query
}  // namespace memoriadb