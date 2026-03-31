#include "api/id_generator.hpp"

#include <atomic>

namespace memoriadb
{
namespace api
{

/**
 * @brief Constructs the atomic identifier generator.
 *
 * Content and embedding identifiers both start from 1.
 */
AtomicIdGenerator::AtomicIdGenerator()
    : next_content_id_(1),
      next_embedding_id_(1)
{
}

/**
 * @brief Generates the next content identifier.
 *
 * fetch_add returns the current value and then increments the counter,
 * which provides a unique monotonic identifier for each call.
 *
 * @return core::ContentId Newly generated content identifier.
 */
core::ContentId AtomicIdGenerator::NextContentId()
{
    return next_content_id_.fetch_add(1, std::memory_order_relaxed);
}

/**
 * @brief Generates the next embedding identifier.
 *
 * fetch_add returns the current value and then increments the counter,
 * which provides a unique monotonic identifier for each call.
 *
 * @return core::EmbeddingId Newly generated embedding identifier.
 */
core::EmbeddingId AtomicIdGenerator::NextEmbeddingId()
{
    return next_embedding_id_.fetch_add(1, std::memory_order_relaxed);
}

}  // namespace api
}  // namespace memoriadb