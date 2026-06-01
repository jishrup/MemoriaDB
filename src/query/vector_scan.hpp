#pragma once

#include <cstddef>
#include <vector>

#include "core/embedding_record.hpp"
#include "core/status.hpp"
#include "query/vector_block.hpp"
#include "query/query_request.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Represents one vector scan hit before content resolution.
 */
struct VectorScanResult
{
    core::EmbeddingId embedding_id;
    core::ContentId content_id;
    float score;
};

/**
 * @brief Represents vector scan response.
 */
struct VectorScanResponse
{
    core::Status status;
    std::vector<VectorScanResult> results;
};

/**
 * @brief Performs exact vector scan over candidate embeddings.
 */
class VectorScan
{
public:
    /**
     * @brief Executes exact vector scan over the provided embeddings.
     *
     * @param request Query request.
     * @param candidates Candidate embedding records.
     * @return VectorScanResponse Scan response.
     */
    static VectorScanResponse Search(const QueryRequest& request,
                                     const std::vector<core::EmbeddingRecord>& candidates);

    /**
     * @brief Executes exact vector scan over a contiguous vector block.
     *
     * @param request Query request.
     * @param block Contiguous vector block.
     * @return VectorScanResponse Scan response.
     */
    static VectorScanResponse SearchBlock(const QueryRequest& request,
                                          const VectorBlock& block);

    /**
     * @brief Executes exact vector scan over a partition of a contiguous vector block.
     *
     * The scan range is half-open: start_index is included and end_index is excluded.
     *
     * @param request Query request.
     * @param block Contiguous vector block.
     * @param start_index Start vector index, inclusive.
     * @param end_index End vector index, exclusive.
     * @return VectorScanResponse Scan response.
     */
    static VectorScanResponse SearchBlockPartition(const QueryRequest& request,
                                                   const VectorBlock& block,
                                                   std::size_t start_index,
                                                   std::size_t end_index);

private:
    /**
     * @brief Computes metric-specific score for a candidate.
     *
     * @param request Query request.
     * @param candidate Candidate embedding record.
     * @return float Computed score.
     */
    static float ComputeScore(const QueryRequest& request,
                              const core::EmbeddingRecord& candidate);

    /**
     * @brief Computes metric-specific score for a raw vector.
     *
     * @param request Query request.
     * @param vector Raw candidate vector.
     * @return float Computed score.
     */
    static float ComputeScoreForVector(const QueryRequest& request,
                                       const std::vector<float>& vector);

    /**
     * @brief Returns true if left result should rank ahead of right result.
     *
     * @param left Left result.
     * @param right Right result.
     * @return true If left result is better.
     * @return false Otherwise.
     */
    static bool IsBetterResult(const VectorScanResult& left,
                               const VectorScanResult& right);
};

}  // namespace query
}  // namespace memoriadb