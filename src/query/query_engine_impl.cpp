#include "query/query_engine_impl.hpp"

#include "query/query_validation.hpp"
#include "query/vector_scan.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Constructs a query engine over the provided storage interfaces.
 *
 * @param content_store Content storage interface.
 * @param embedding_store Embedding storage interface.
 */
QueryEngineImpl::QueryEngineImpl(const storage::ContentStore& content_store,
                                 const storage::EmbeddingStore& embedding_store) : content_store_(content_store),
                                                                                   embedding_store_(embedding_store)
{
}

/**
 * @brief Executes a Phase 1 search request.
 *
 * @param request Query request containing vector and search constraints.
 * @return api::SearchResult Search status and response payload.
 */
api::SearchResult QueryEngineImpl::Search(const QueryRequest& request) const
{
    api::SearchResult search_result;
    search_result.status = core::Status::Ok();

    // Validate the incoming query before touching storage.
    // Returning early here prevents invalid requests from entering execution.
    core::Status validation_status = QueryValidation::ValidateQueryRequest(request);

    if (!validation_status.IsOk())
    {
        search_result.status = validation_status;
        return search_result;
    }

    // Fetch all embeddings from the embedding store.
    // Phase 1 uses full scan retrieval, so all embeddings are loaded as candidates.
    storage::GetEmbeddingRecordsResult all_embeddings_result = embedding_store_.GetAllEmbeddingRecords();

    // If embedding retrieval fails, search cannot continue.
    if (!all_embeddings_result.status.IsOk())
    {
        search_result.status = all_embeddings_result.status;
        return search_result;
    }

    // Keep only embeddings that are compatible with the query embedding space,
    // dimension, and distance metric.
    std::vector<core::EmbeddingRecord> compatible_embeddings = FilterCompatibleEmbeddings(request, all_embeddings_result.records);

    // Apply metadata filtering using ContentRecord metadata associated with each embedding.
    // Only embeddings whose linked content satisfies all query metadata filters are retained.
    std::vector<core::EmbeddingRecord> metadata_filtered_embeddings = FilterByMetadata(request, compatible_embeddings);

    // Apply modality filtering using the modality of the linked ContentRecord.
    // Only embeddings whose associated content matches the requested modality scope are retained.
    std::vector<core::EmbeddingRecord> modality_filtered_embeddings = FilterByModality(request, metadata_filtered_embeddings);

    // Apply temporal filtering using the linked ContentRecord timestamps.
    // Time filtering belongs to logical content, not embedding artifacts.
    std::vector<core::EmbeddingRecord> time_filtered_embeddings = FilterByTimeRange(request, modality_filtered_embeddings);

    // Exact scan over the filtered candidate set.
    // An empty candidate set is not an error; it simply means no matches.
    VectorScanResponse scan_response = VectorScan::Search(request, time_filtered_embeddings);

    // If vector scan fails, return that execution failure.
    if (!scan_response.status.IsOk())
    {
        search_result.status = scan_response.status;
        return search_result;
    }

    // Resolve each scan hit back to its logical content object.
    // MemoriaDB always returns content-backed results rather than raw vector hits alone.
    for (const VectorScanResult& scan_result : scan_response.results)
    {
        storage::GetContentRecordResult content_result = content_store_.GetContentRecordById(scan_result.content_id);

        // If content cannot be resolved, skip this hit.
        // Phase 1 chooses resilience here so one inconsistent record does not fail the whole query.
        if (!content_result.status.IsOk() || !content_result.record.has_value())
        {
            continue;
        }

        storage::GetEmbeddingRecordResult embedding_result = embedding_store_.GetEmbeddingRecordById(scan_result.embedding_id);

        // If embedding cannot be resolved for optional vector return, skip this hit.
        if (!embedding_result.status.IsOk() || !embedding_result.record.has_value())
        {
            continue;
        }

        QueryResult result = BuildQueryResult(scan_result,
                                              content_result.record.value(),
                                              request.ranking_options.include_vectors,
                                              embedding_result.record.value());

        search_result.response.results.push_back(result);
    }

    ApplyRecencyRanking(request, search_result.response.results);

    return search_result;
}

/**
 * @brief Filters candidate embeddings by query compatibility.
 *
 * @param request Query request.
 * @param records Input embedding records.
 * @return std::vector<core::EmbeddingRecord> Compatible embeddings.
 */
std::vector<core::EmbeddingRecord> QueryEngineImpl::FilterCompatibleEmbeddings(const QueryRequest& request,
                                                                               const std::vector<core::EmbeddingRecord>& records) const
{
    std::vector<core::EmbeddingRecord> compatible_records;

    // Reserve input size as an upper bound to reduce reallocations.
    compatible_records.reserve(records.size());

    for (const core::EmbeddingRecord& record : records)
    {
        // Only keep records that match the query embedding space, dimension, and metric.
        core::Status compatibility_status = QueryValidation::ValidateQueryEmbeddingCompatibility(request, record);

        // Skip incompatible embeddings rather than failing the whole query.
        // This keeps Phase 1 full scan robust and predictable.
        if (!compatibility_status.IsOk())
        {
            continue;
        }

        compatible_records.push_back(record);
    }

    return compatible_records;
}

/**
 * @brief Builds a QueryResult from a scanned hit and resolved content record.
 *
 * @param scan_result Vector scan hit.
 * @param content_record Resolved content record.
 * @param include_vectors Whether vectors should be returned in the result.
 * @param embedding_record Embedding record associated with the hit.
 * @return QueryResult Constructed query result.
 */
QueryResult QueryEngineImpl::BuildQueryResult(const VectorScanResult& scan_result,
                                              const core::ContentRecord& content_record,
                                              bool include_vectors,
                                              const core::EmbeddingRecord& embedding_record) const
{
    QueryResult result;

    // Preserve the content identity selected by vector search.
    result.content_id = content_record.content_id;

    // Preserve the exact vector scan score.
    result.score = scan_result.score;

    // Return logical modality from the content record.
    result.modality = content_record.modality;

    // content_ref is used for externally referenced large objects.
    if (content_record.blob_ref.has_value())
    {
        result.content_ref = content_record.blob_ref.value();
    }

    // snippet is a useful preview for downstream agents and clients.
    // For Phase 1, inline raw_text is returned directly as the snippet.
    if (content_record.raw_text.has_value())
    {
        result.snippet = content_record.raw_text.value();
    }

    // Metadata is returned to support client-side context and inspection.
    result.metadata = content_record.metadata;

    // created_at helps later temporal ranking and debugging.
    result.created_at = content_record.created_at;

    // Vectors are optional because content-backed retrieval is the default model.
    // They are only returned when explicitly requested.
    if (include_vectors)
    {
        result.vector = embedding_record.vector;
    }

    return result;
}

/**
 * @brief Filters candidate embeddings using the linked content timestamp range.
 *
 * This function applies temporal filtering based on the timestamps stored
 * in the associated ContentRecord objects. Since embeddings are derived
 * artifacts, time-based filtering is performed on the logical content
 * timestamps rather than embedding timestamps.
 *
 * If a time range is specified in the QueryRequest, only embeddings whose
 * associated ContentRecord timestamps fall within the requested range are
 * retained. If no time range is specified, the input embeddings are returned
 * unchanged.
 *
 * Embeddings whose associated content records cannot be resolved are skipped
 * to maintain consistency and avoid invalid timestamp comparisons.
 *
 * @param request Query request containing optional time range constraints.
 * @param embeddings Compatible embedding candidates to filter.
 * @return std::vector<core::EmbeddingRecord> Embeddings that satisfy the
 *         requested time range constraints.
 */
std::vector<core::EmbeddingRecord> QueryEngineImpl::FilterByTimeRange(const QueryRequest& request,
                                                                      const std::vector<core::EmbeddingRecord>& embeddings) const
{
    // If no time range is provided, return the input unchanged.
    // There is nothing to filter temporally in this case.
    if (!request.time_range.start.has_value() && !request.time_range.end.has_value())
    {
        return embeddings;
    }

    std::vector<core::EmbeddingRecord> filtered_embeddings;
    filtered_embeddings.reserve(embeddings.size());

    for (const core::EmbeddingRecord& embedding : embeddings)
    {
        storage::GetContentRecordResult content_result = content_store_.GetContentRecordById(embedding.content_id);

        // If the linked content record cannot be resolved, skip this embedding.
        // Time filtering depends on content timestamps, so unresolved content
        // cannot be evaluated safely.
        if (!content_result.status.IsOk() || !content_result.record.has_value())
        {
            continue;
        }

        const core::ContentRecord& content_record = content_result.record.value();
        bool keep_embedding = true;

        // Apply lower bound if provided.
        if (request.time_range.start.has_value() && content_record.created_at < request.time_range.start.value())
        {
            keep_embedding = false;
        }

        // Apply upper bound if provided.
        if (request.time_range.end.has_value() && content_record.created_at > request.time_range.end.value())
        {
            keep_embedding = false;
        }

        // Keep only embeddings whose linked content falls inside the requested time window.
        if (keep_embedding)
        {
            filtered_embeddings.push_back(embedding);
        }
    }

    return filtered_embeddings;
}

/**
 * @brief Applies recency-aware ranking to search results.
 *
 * When prefer_recent is enabled, results are sorted by:
 * 1) semantic score
 * 2) recency (created_at)
 *
 * This preserves semantic relevance while preferring newer content.
 */
void QueryEngineImpl::ApplyRecencyRanking(const QueryRequest& request,
                                          std::vector<QueryResult>& results) const
{
    // If recency preference is not requested, do nothing.
    if (!request.ranking_options.prefer_recent)
    {
        return;
    }

    std::sort(results.begin(), results.end(),
              [](const QueryResult& a, const QueryResult& b)
              {
                  // Primary: semantic score
                  if (a.score != b.score)
                  {
                      return a.score > b.score;
                  }

                  // Secondary: recency
                  return a.created_at > b.created_at;
              });
}

/**
 * @brief Filters embeddings using metadata from their linked content records.
 *
 * Each embedding is resolved to its associated ContentRecord. The content
 * metadata must satisfy every filter key-value pair present in the request.
 *
 * If no metadata filters are present, the input embeddings are returned
 * unchanged.
 *
 * Embeddings whose linked content records cannot be resolved are skipped.
 *
 * @param request Query request containing metadata filters.
 * @param embeddings Compatible embedding candidates.
 * @return std::vector<core::EmbeddingRecord> Embeddings that satisfy the
 *         metadata filter constraints.
 */
std::vector<core::EmbeddingRecord> QueryEngineImpl::FilterByMetadata(const QueryRequest& request,
                                                                     const std::vector<core::EmbeddingRecord>& embeddings) const
{
    // If there are no metadata filters, return the input unchanged.
    if (request.filters.empty())
    {
        return embeddings;
    }

    std::vector<core::EmbeddingRecord> filtered_embeddings;
    filtered_embeddings.reserve(embeddings.size());

    for (const core::EmbeddingRecord& embedding : embeddings)
    {
        storage::GetContentRecordResult content_result = content_store_.GetContentRecordById(embedding.content_id);

        // If linked content cannot be resolved, skip this embedding.
        if (!content_result.status.IsOk() || !content_result.record.has_value())
        {
            continue;
        }

        const core::ContentRecord& content_record = content_result.record.value();
        bool matches_all_filters = true;

        for (const auto& filter_entry : request.filters)
        {
            const auto metadata_iterator = content_record.metadata.find(filter_entry.first);

            // If the metadata key is missing, this record does not match.
            if (metadata_iterator == content_record.metadata.end())
            {
                matches_all_filters = false;
                break;
            }

            // If the metadata value differs, this record does not match.
            if (metadata_iterator->second != filter_entry.second)
            {
                matches_all_filters = false;
                break;
            }
        }

        // Keep only embeddings whose linked content satisfies all filters.
        if (matches_all_filters)
        {
            filtered_embeddings.push_back(embedding);
        }
    }

    return filtered_embeddings;
}

/**
 * @brief Filters embeddings using the modality of their linked content records.
 *
 * This function resolves each embedding to its associated ContentRecord and
 * keeps only those whose modality matches the modality scope specified in the
 * QueryRequest.
 *
 * If no modality scope is specified, the input embeddings are returned unchanged.
 *
 * Embeddings whose linked content records cannot be resolved are skipped to
 * maintain consistency and avoid invalid content references.
 *
 * @param request Query request containing optional modality scope.
 * @param embeddings Candidate embeddings to filter.
 * @return std::vector<core::EmbeddingRecord> Embeddings whose linked content
 *         records match the requested modality scope.
 */
std::vector<core::EmbeddingRecord> QueryEngineImpl::FilterByModality(const QueryRequest& request,
                                                                     const std::vector<core::EmbeddingRecord>& embeddings) const
{
    // If no modality scope is specified, return the input unchanged.
    if (!request.modality_scope.has_value())
    {
        return embeddings;
    }

    std::vector<core::EmbeddingRecord> filtered_embeddings;
    filtered_embeddings.reserve(embeddings.size());

    for (const core::EmbeddingRecord& embedding : embeddings)
    {
        storage::GetContentRecordResult content_result = content_store_.GetContentRecordById(embedding.content_id);

        // If the linked content record cannot be resolved, skip this embedding.
        // Modality filtering depends on ContentRecord information.
        if (!content_result.status.IsOk() || !content_result.record.has_value())
        {
            continue;
        }

        const core::ContentRecord& content_record = content_result.record.value();

        // Keep only embeddings whose linked content matches the requested modality.
        if (content_record.modality == request.modality_scope.value())
        {
            filtered_embeddings.push_back(embedding);
        }
    }

    return filtered_embeddings;
}

}  // namespace query
}  // namespace memoriadb