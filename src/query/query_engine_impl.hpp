#pragma once

#include "vector_scan.hpp"

#include "api/query_engine.hpp"
#include "storage/common/content_store.hpp"
#include "storage/common/embedding_store.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Phase 1 concrete query engine implementation for MemoriaDB.
 *
 * QueryEngineImpl wires together:
 * - query validation
 * - embedding retrieval
 * - compatibility filtering
 * - exact vector scan
 * - content resolution
 * - content backed query response construction
 *
 * Phase 1 intentionally keeps execution simple and exact:
 * - no ANN index
 * - no SIMD optimization
 * - no graph expansion yet
 * - no advanced ranking yet
 */
class QueryEngineImpl : public api::QueryEngine
{
public:
    /**
     * @brief Constructs a query engine over the provided storage interfaces.
     *
     * The query engine does not own the stores. It operates on externally
     * managed storage implementations through stable Phase 1 interfaces.
     *
     * @param content_store Content storage interface.
     * @param embedding_store Embedding storage interface.
     */
    QueryEngineImpl(const storage::ContentStore& content_store,
                    const storage::EmbeddingStore& embedding_store);

    /**
     * @brief Executes a Phase 1 search request.
     *
     * Search flow:
     * - validate query request
     * - fetch all embeddings
     * - filter embeddings by compatibility
     * - run exact vector scan
     * - resolve content records
     * - build content backed query response
     *
     * @param request Query request containing vector and search constraints.
     * @return api::SearchResult Search status and response payload.
     */
    api::SearchResult Search(const QueryRequest& request) const override;

private:
    /**
     * @brief Filters candidate embeddings by query compatibility.
     *
     * Only embeddings compatible with the request's embedding space, dimension,
     * and distance metric are retained for exact scan.
     *
     * @param request Query request.
     * @param records Input embedding records.
     * @return std::vector<core::EmbeddingRecord> Compatible embeddings.
     */
    std::vector<core::EmbeddingRecord> FilterCompatibleEmbeddings(const QueryRequest& request,
                                                                  const std::vector<core::EmbeddingRecord>& records) const;

    /**
     * @brief Builds a QueryResult from a scanned hit and resolved content record.
     *
     * @param scan_result Vector scan hit.
     * @param content_record Resolved content record.
     * @param include_vectors Whether vectors should be returned in the result.
     * @param embedding_record Embedding record associated with the hit.
     * @return QueryResult Constructed query result.
     */
    QueryResult BuildQueryResult(const VectorScanResult& scan_result,
                                 const core::ContentRecord& content_record,
                                 bool include_vectors,
                                 const core::EmbeddingRecord& embedding_record) const;

    /**
     * @brief Filters embeddings based on content timestamp range.
     *
     * @param request Query request
     * @param embeddings Compatible embeddings
     * @return std::vector<core::EmbeddingRecord> Time filtered embeddings
     */
    std::vector<core::EmbeddingRecord> FilterByTimeRange(const QueryRequest& request,
                                                         const std::vector<core::EmbeddingRecord>& embeddings) const;

    /**
     * @brief Applies recency-aware ranking to search results.
     *
     * When prefer_recent is enabled, newer content is given preference
     * while preserving semantic ranking quality.
     *
     * @param request Query request.
     * @param results Mutable search results.
     */
    void ApplyRecencyRanking(const QueryRequest& request,
                             std::vector<QueryResult>& results) const;

    /**
     * @brief Filters embeddings using metadata from their linked content records.
     *
     * This function resolves each embedding to its associated ContentRecord and
     * checks whether the record metadata satisfies all key-value filters present
     * in the QueryRequest.
     *
     * Embeddings whose linked content records cannot be resolved are skipped.
     *
     * @param request Query request containing metadata filters.
     * @param embeddings Compatible embedding candidates.
     * @return std::vector<core::EmbeddingRecord> Embeddings whose linked content
     *         records satisfy the metadata filter constraints.
     */
    std::vector<core::EmbeddingRecord> FilterByMetadata(const QueryRequest& request,
                                                        const std::vector<core::EmbeddingRecord>& embeddings) const;

    /**
     * @brief Filters embeddings using the modality of their linked content records.
     *
     * This function resolves each embedding to its associated ContentRecord and
     * keeps only those whose modality matches the modality scope specified in the
     * QueryRequest.
     *
     * If no modality scope is specified, the input embeddings are returned unchanged.
     *
     * Embeddings whose linked content records cannot be resolved are skipped.
     *
     * @param request Query request containing optional modality scope.
     * @param embeddings Candidate embeddings to filter.
     * @return std::vector<core::EmbeddingRecord> Embeddings whose linked content
     *         records match the requested modality scope.
     */
    std::vector<core::EmbeddingRecord> FilterByModality(const QueryRequest& request,
                                                        const std::vector<core::EmbeddingRecord>& embeddings) const;


    const storage::ContentStore& content_store_;      // Content storage dependency.
    const storage::EmbeddingStore& embedding_store_;  // Embedding storage dependency.
};

}  // namespace query
}  // namespace memoriadb