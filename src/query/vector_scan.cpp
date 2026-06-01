#include "query/vector_scan.hpp"

#include <algorithm>
#include <limits>
#include <queue>
#include <vector>

#include "query/distance_kernel.hpp"

namespace memoriadb
{
namespace query
{
namespace
{

/**
 * @brief Comparator that keeps the worst result at the top of the heap.
 */
struct WorstResultFirstComparator
{
    /**
     * @brief Returns true if left should be ordered after right in the heap.
     *
     * @param left Left scan result.
     * @param right Right scan result.
     * @return true If left is better than right.
     * @return false Otherwise.
     */
    bool operator()(const VectorScanResult& left,
                    const VectorScanResult& right) const
    {
        if (left.score != right.score)
        {
            return left.score > right.score;
        }

        return left.embedding_id < right.embedding_id;
    }
};

/**
 * @brief Inserts a scan result into a bounded top-k heap.
 *
 * @param result Candidate scan result.
 * @param top_k Maximum number of retained results.
 * @param top_results Bounded heap of retained top-k results.
 */
void InsertIntoTopKHeap(VectorScanResult result,
                        std::uint32_t top_k,
                        std::priority_queue<VectorScanResult,
                                            std::vector<VectorScanResult>,
                                            WorstResultFirstComparator>& top_results)
{
    if (top_results.size() < top_k)
    {
        top_results.push(result);
        return;
    }

    const VectorScanResult& current_worst_result = top_results.top();

    if (current_worst_result.score != result.score)
    {
        if (result.score > current_worst_result.score)
        {
            top_results.pop();
            top_results.push(result);
        }

        return;
    }

    if (result.embedding_id < current_worst_result.embedding_id)
    {
        top_results.pop();
        top_results.push(result);
    }
}

/**
 * @brief Converts a bounded top-k heap into sorted scan results.
 *
 * @param top_results Bounded heap of retained top-k results.
 * @return std::vector<VectorScanResult> Sorted result list.
 */
std::vector<VectorScanResult> DrainTopKHeap(std::priority_queue<VectorScanResult,
                                                               std::vector<VectorScanResult>,
                                                               WorstResultFirstComparator>& top_results)
{
    std::vector<VectorScanResult> results;
    results.reserve(top_results.size());

    while (!top_results.empty())
    {
        results.push_back(top_results.top());
        top_results.pop();
    }

    std::sort(results.begin(),
              results.end(),
              [](const VectorScanResult& left, const VectorScanResult& right)
              {
                  if (left.score != right.score)
                  {
                      return left.score > right.score;
                  }

                  return left.embedding_id < right.embedding_id;
              });

    return results;
}

}  // namespace

/**
 * @brief Executes exact vector scan over the provided embeddings.
 *
 * @param request Query request containing query vector and metric.
 * @param candidates Candidate embedding records to scan.
 * @return VectorScanResponse Scan status and ranked results.
 */
VectorScanResponse VectorScan::Search(const QueryRequest& request,
                                      const std::vector<core::EmbeddingRecord>& candidates)
{
    VectorScanResponse response;
    response.status = core::Status::Ok();

    if (request.top_k == 0 || candidates.empty())
    {
        return response;
    }

    std::priority_queue<VectorScanResult, std::vector<VectorScanResult>, WorstResultFirstComparator> top_results;

    for (std::size_t index = 0; index < candidates.size(); index++)
    {
        const core::EmbeddingRecord& candidate = candidates[index];

        VectorScanResult result;
        result.embedding_id = candidate.embedding_id;
        result.content_id = candidate.content_id;
        result.score = ComputeScore(request, candidate);

        InsertIntoTopKHeap(result, request.top_k, top_results);
    }

    response.results = DrainTopKHeap(top_results);

    return response;
}

/**
 * @brief Executes exact vector scan over a contiguous vector block.
 *
 * @param request Query request containing query vector and metric.
 * @param block Contiguous vector block.
 * @return VectorScanResponse Scan status and ranked results.
 */
VectorScanResponse VectorScan::SearchBlock(const QueryRequest& request,
                                           const VectorBlock& block)
{
    return SearchBlockPartition(request, block, 0, block.vector_count);
}

/**
 * @brief Executes exact vector scan over a partition of a contiguous vector block.
 *
 * The scan range is half-open: start_index is included and end_index is excluded.
 * Invalid or empty ranges return an empty successful response.
 *
 * @param request Query request containing query vector and metric.
 * @param block Contiguous vector block.
 * @param start_index Start vector index, inclusive.
 * @param end_index End vector index, exclusive.
 * @return VectorScanResponse Scan status and ranked results.
 */
VectorScanResponse VectorScan::SearchBlockPartition(const QueryRequest& request,
                                                    const VectorBlock& block,
                                                    std::size_t start_index,
                                                    std::size_t end_index)
{
    VectorScanResponse response;
    response.status = core::Status::Ok();

    if (request.top_k == 0 || block.vector_count == 0)
    {
        return response;
    }

    if (start_index >= end_index || start_index >= block.vector_count)
    {
        return response;
    }

    const std::size_t bounded_end_index = end_index > block.vector_count ? block.vector_count : end_index;

    std::priority_queue<VectorScanResult,
                        std::vector<VectorScanResult>,
                        WorstResultFirstComparator> top_results;

    for (std::size_t vector_index = start_index; vector_index < bounded_end_index; vector_index++)
    {
        const std::size_t vector_offset = vector_index * static_cast<std::size_t>(block.dimension);

        const float* candidate_vector = block.vector_data.data() + vector_offset;

        VectorScanResult result;
        result.embedding_id = block.embedding_ids[vector_index];
        result.content_id = block.content_ids[vector_index];

        switch (request.distance_metric)
        {
            case core::DistanceMetric::Cosine:
            {
                result.score = DistanceKernel::ComputeCosineSimilarity(request.query_vector.data(),
                                                                       candidate_vector,
                                                                       block.dimension);
                break;
            }

            case core::DistanceMetric::L2:
            {
                result.score = DistanceKernel::ComputeNegativeL2DistanceScalar(request.query_vector.data(),
                                                                               candidate_vector,
                                                                               block.dimension);
                break;
            }

            case core::DistanceMetric::DotProduct:
            {
                result.score = DistanceKernel::ComputeDotProductScalar(request.query_vector.data(),
                                                                       candidate_vector,
                                                                       block.dimension);
                break;
            }
        }

        InsertIntoTopKHeap(result, request.top_k, top_results);
    }

    response.results = DrainTopKHeap(top_results);

    return response;
}

/**
 * @brief Computes the metric-specific score for a query and candidate vector.
 *
 * @param request Query request containing distance metric.
 * @param candidate Candidate embedding record.
 * @return float Computed score.
 */
float VectorScan::ComputeScore(const QueryRequest& request,
                               const core::EmbeddingRecord& candidate)
{
    return ComputeScoreForVector(request, candidate.vector);
}

/**
 * @brief Computes the metric-specific score for a raw vector.
 *
 * @param request Query request containing distance metric.
 * @param vector Raw candidate vector.
 * @return float Computed score.
 */
float VectorScan::ComputeScoreForVector(const QueryRequest& request,
                                        const std::vector<float>& vector)
{
    switch (request.distance_metric)
    {
        case core::DistanceMetric::Cosine:
        {
            return DistanceKernel::ComputeCosineSimilarity(request.query_vector, vector);
        }

        case core::DistanceMetric::L2:
        {
            return DistanceKernel::ComputeNegativeL2DistanceScalar(request.query_vector, vector);
        }

        case core::DistanceMetric::DotProduct:
        {
            return DistanceKernel::ComputeDotProductScalar(request.query_vector, vector);
        }
    }

    return -std::numeric_limits<float>::infinity();
}

/**
 * @brief Returns true if the left result should rank ahead of the right result.
 *
 * @param left Left result.
 * @param right Right result.
 * @return true If left ranks ahead of right.
 * @return false Otherwise.
 */
bool VectorScan::IsBetterResult(const VectorScanResult& left,
                                const VectorScanResult& right)
{
    if (left.score != right.score)
    {
        return left.score > right.score;
    }

    return left.embedding_id < right.embedding_id;
}

}  // namespace query
}  // namespace memoriadb