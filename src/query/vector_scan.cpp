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
 *
 * The bounded top-k heap needs quick access to the current worst retained
 * result. If a newly scanned result is better than that worst retained result,
 * the heap replaces it.
 */
struct WorstResultFirstComparator
{
    /**
     * @brief Returns true if left should be ordered after right in the heap.
     *
     * std::priority_queue keeps the highest-priority element at top. By using
     * VectorScan::IsBetterResult-style ordering inverted through this comparator,
     * the top of the heap becomes the worst result among the currently retained
     * top-k candidates.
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

        if (top_results.size() < request.top_k)
        {
            top_results.push(result);
            continue;
        }

        const VectorScanResult& current_worst_result = top_results.top();

        if (IsBetterResult(result, current_worst_result))
        {
            top_results.pop();
            top_results.push(result);
        }
    }

    response.results.reserve(top_results.size());

    while (!top_results.empty())
    {
        response.results.push_back(top_results.top());
        top_results.pop();
    }

    std::sort(response.results.begin(), response.results.end(), IsBetterResult);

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
    switch (request.distance_metric)
    {
        case core::DistanceMetric::Cosine:
        {
            return DistanceKernel::ComputeCosineSimilarity(request.query_vector, candidate.vector);
        }

        case core::DistanceMetric::L2:
        {
            return DistanceKernel::ComputeNegativeL2DistanceScalar(request.query_vector, candidate.vector);
        }

        case core::DistanceMetric::DotProduct:
        {
            return DistanceKernel::ComputeDotProductScalar(request.query_vector, candidate.vector);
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