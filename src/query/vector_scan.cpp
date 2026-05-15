#include "query/vector_scan.hpp"

#include <algorithm>
#include <limits>

#include "query/distance_kernel.hpp"

namespace memoriadb
{
namespace query
{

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

    response.results.reserve(candidates.size());

    const config::SystemConfig system_config = config::DetectSystemConfig();

    const std::size_t prefetch_distance = config::ComputeVectorScanPrefetchDistance(request.dimension, system_config);

    for (std::size_t index = 0; index < candidates.size(); index++)
    {
        PrefetchCandidateVector(candidates, index + prefetch_distance);

        const core::EmbeddingRecord& candidate = candidates[index];

        VectorScanResult result;
        result.embedding_id = candidate.embedding_id;
        result.content_id = candidate.content_id;
        result.score = ComputeScore(request, candidate);

        response.results.push_back(result);
    }

    std::sort(response.results.begin(), response.results.end(), IsBetterResult);

    if (response.results.size() > request.top_k)
    {
        response.results.resize(request.top_k);
    }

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