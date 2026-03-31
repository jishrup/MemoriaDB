// src/core/content_record.hpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

#include "src/core/modality.hpp"
#include "src/core/types.hpp"

namespace memoriadb
{
namespace core
{

/**
 * @brief Generic structured metadata map for Phase 1.
 *
 * Phase 1 keeps metadata simple as string key value pairs.
 * This can be evolved to richer typed metadata later.
 */
using MetadataMap = std::unordered_map<std::string, std::string>;

/**
 * @brief Generic provenance map for source and lineage information.
 *
 * Provenance records where the content came from and how it was produced.
 */
using ProvenanceMap = std::unordered_map<std::string, std::string>;

/**
 * @brief Logical memory object stored in MemoriaDB.
 *
 * A ContentRecord represents the actual content being remembered.
 * Embeddings are stored separately and linked through content_id.
 */
struct ContentRecord
{
    ContentId content_id {0};                       // Unique identifier for the logical content record.

    TenantId tenant_id;                             // Tenant boundary for top level ownership isolation.
    AppId app_id;                                   // Application boundary inside a tenant.
    AgentId agent_id;                               // Agent boundary inside an application.
    UserId user_id;                                 // End user boundary inside an application or agent.
    SessionId session_id;                           // Session or conversation boundary.

    ExternalObjectId external_object_id;            // Optional client supplied stable identity.

    Modality modality {Modality::Text};             // Logical modality of the content object.

    std::optional<std::string> raw_text;            // Inline textual content for text and document chunks.
    std::optional<std::string> blob_ref;            // External reference to large binary content.

    MetadataMap metadata;                           // Structured metadata attached to the content.
    ProvenanceMap provenance;                       // Source and lineage information for the content.

    Timestamp created_at {0};                       // Creation timestamp.
    Timestamp updated_at {0};                       // Last update timestamp.

    std::optional<Timestamp> valid_from;            // Optional start of logical validity window.
    std::optional<Timestamp> valid_to;              // Optional end of logical validity window.

    std::uint64_t version_number {1};               // Version number of this content record.
    std::optional<ContentId> supersedes_content_id; // Optional prior content record superseded by this one.

    double importance_score {0.0};                  // Importance score for ranking or retention use.
    std::string importance_source;                  // Source of the importance value.
    bool pinned {false};                            // Whether this content is explicitly pinned.

    std::uint64_t access_count {0};                 // Number of times this content has been accessed.
    std::optional<Timestamp> last_accessed_at;      // Last access timestamp.
};

}  // namespace core
}  // namespace memoriadb