#pragma once

#include <atomic>

#include "core/types.hpp"

namespace memoriadb
{
namespace api
{

/**
 * @brief Abstract identifier generator contract for MemoriaDB.
 *
 * Phase 1 uses this interface to generate stable internal identifiers
 * for content and embedding records.
 *
 * The interface is intentionally narrow:
 * - generate content identifiers
 * - generate embedding identifiers
 *
 * Additional identifier domains can be added later if needed.
 */
class IdGenerator
{
public:
    /**
     * @brief Virtual destructor for interface type.
     */
    virtual ~IdGenerator() = default;

    /**
     * @brief Generates the next unique content identifier.
     *
     * @return core::ContentId Newly generated content identifier.
     */
    virtual core::ContentId NextContentId() = 0;

    /**
     * @brief Generates the next unique embedding identifier.
     *
     * @return core::EmbeddingId Newly generated embedding identifier.
     */
    virtual core::EmbeddingId NextEmbeddingId() = 0;
};

/**
 * @brief Thread safe monotonic identifier generator for Phase 1.
 *
 * This implementation is suitable for a single node Phase 1 system.
 * It uses independent counters for content and embedding identifiers.
 */
class AtomicIdGenerator : public IdGenerator
{
public:
    /**
     * @brief Constructs a generator with default starting values.
     *
     * Identifiers start from 1 to keep 0 available as a sentinel if needed.
     */
    AtomicIdGenerator();

    /**
     * @brief Generates the next unique content identifier.
     *
     * @return core::ContentId Newly generated content identifier.
     */
    core::ContentId NextContentId() override;

    /**
     * @brief Generates the next unique embedding identifier.
     *
     * @return core::EmbeddingId Newly generated embedding identifier.
     */
    core::EmbeddingId NextEmbeddingId() override;

private:
    std::atomic<core::ContentId> next_content_id_;        // Next content identifier to allocate.
    std::atomic<core::EmbeddingId> next_embedding_id_;    // Next embedding identifier to allocate.
};

}  // namespace api
}  // namespace memoriadb