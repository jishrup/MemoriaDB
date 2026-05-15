#pragma once

#include <cstddef>
#include <cstddef>
#include <vector>

#include "core/embedding_record.hpp"
#include "core/status.hpp"
#include "query/query_request.hpp"

namespace
{

/**
 * @brief Number of candidates ahead to prefetch during vector scan.
 *
 * A small forward-prefetch distance helps overlap memory access latency with
 * current SIMD distance computation without excessively polluting caches.
 */
constexpr std::size_t kPrefetchDistance = 4;

/**
 * @brief Prefetches embedding vector memory for upcoming scan candidates.
 *
 * This is a lightweight Phase 2B cache-aware optimization intended to reduce
 * memory-access stalls during exact vector scan execution.
 *
 * @param candidates Candidate embedding records.
 * @param index Candidate index to prefetch.
 */
void PrefetchCandidateVector(const std::vector<memoriadb::core::EmbeddingRecord>& candidates,
                             std::size_t index)
{
    if (index >= candidates.size())
    {
        return;
    }

    const float* vector_data = candidates[index].vector.data();

#if defined(__GNUC__) || defined(__clang__)
    __builtin_prefetch(vector_data, 0, 1);
#endif
}

}  // namespace

namespace memoriadb
{
namespace query
{

/**
 * @brief Represents one candidate hit produced by exact vector scan.
 *
 * This structure stores the matched embedding identifier, linked content
 * identifier, and computed similarity or distance score.
 */
struct VectorScanResult
{
    core::EmbeddingId embedding_id {0};  // Identifier of the matched embedding.
    core::ContentId content_id {0};      // Identifier of the linked content record.
    float score {0.0F};                  // Computed score for the match.
};

/**
 * @brief Result wrapper for exact vector scan execution.
 *
 * This keeps vector scan execution explicit by returning both the operation
 * status and the ranked hit list.
 */
struct VectorScanResponse
{
    core::Status status;                      // Operation status.
    std::vector<VectorScanResult> results;    // Ranked vector scan results.
};

/**
 * @brief Exact Phase 1 vector scan utility for MemoriaDB.
 *
 * VectorScan performs exact scalar search over a collection of embedding
 * records. It is the baseline retrieval path for Phase 1 before SIMD,
 * ANN indexing, or GPU acceleration are introduced.
 */
class VectorScan
{
public:
    /**
     * @brief Executes exact vector scan over the provided embeddings.
     *
     * This function:
     * - validates query and embedding compatibility externally
     * - computes score for each candidate
     * - selects top_k results
     * - returns ranked matches
     *
     * @param request Query request containing query vector and metric.
     * @param candidates Candidate embedding records to scan.
     * @return VectorScanResponse Scan status and ranked results.
     */
    static VectorScanResponse Search(const QueryRequest& request,
                                     const std::vector<core::EmbeddingRecord>& candidates);

private:

    /**
     * @brief Computes the metric-specific score for a query and candidate vector.
     *
     * @param request Query request containing distance metric.
     * @param candidate Candidate embedding record.
     * @return float Computed score.
     */
    static float ComputeScore(const QueryRequest& request,
                              const core::EmbeddingRecord& candidate);

    /**
     * @brief Returns true if the left result should rank ahead of the right result.
     *
     * Phase 1 ranking is simple:
     * - higher score ranks better
     * - smaller embedding_id breaks ties deterministically
     *
     * @param left Left result.
     * @param right Right result.
     * @return true If left ranks ahead of right.
     * @return false Otherwise.
     */
    static bool IsBetterResult(const VectorScanResult& left,
                               const VectorScanResult& right);
};

}  // namespace query
}  // namespace memoriadb