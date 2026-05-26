#pragma once

#include <vector>

#include "core/embedding_record.hpp"
#include "query/vector_block.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Builds contiguous vector scan blocks from embedding records.
 */
class VectorBlockBuilder
{
public:
    /**
     * @brief Builds a contiguous vector block from embedding records.
     *
     * @param embeddings Source embedding records.
     * @return VectorBlock Contiguous vector block.
     */
    static VectorBlock Build(const std::vector<core::EmbeddingRecord>& embeddings);
};

}  // namespace query
}  // namespace memoriadb