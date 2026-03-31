// src/core/types.hpp
#pragma once

#include <cstdint>
#include <string>

namespace memoriadb
{
namespace core
{

/**
 * @brief Unique identifier type for a logical content object.
 *
 * A ContentId identifies a ContentRecord inside MemoriaDB.
 */
using ContentId = std::uint64_t;

/**
 * @brief Unique identifier type for an embedding object.
 *
 * An EmbeddingId identifies an EmbeddingRecord inside MemoriaDB.
 */
using EmbeddingId = std::uint64_t;

/**
 * @brief Identifier type for tenant level isolation.
 *
 * A tenant is the top level ownership boundary in the system.
 */
using TenantId = std::string;

/**
 * @brief Identifier type for application level isolation.
 *
 * Multiple applications may exist within a tenant.
 */
using AppId = std::string;

/**
 * @brief Identifier type for agent level isolation.
 *
 * Multiple agents may exist within an application.
 */
using AgentId = std::string;

/**
 * @brief Identifier type for end user isolation.
 *
 * This field prevents cross user leakage inside the same tenant or app.
 */
using UserId = std::string;

/**
 * @brief Identifier type for session or conversation isolation.
 *
 * This field helps scope retrieval to a specific conversation or task session.
 */
using SessionId = std::string;

/**
 * @brief Optional client provided stable external object identifier.
 *
 * This is useful for upsert semantics, versioning, and lineage tracking.
 */
using ExternalObjectId = std::string;

/**
 * @brief Timestamp type used across MemoriaDB.
 *
 * Phase 1 keeps this as a simple signed integer.
 * The exact unit should be standardized project wide later.
 */
using Timestamp = std::int64_t;

}  // namespace core
}  // namespace memoriadb