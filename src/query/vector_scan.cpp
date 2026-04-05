#include "query/vector_scan.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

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

    // Reserve enough space up front to reduce reallocations during scanning.
    response.results.reserve(candidates.size());

    // Score every candidate embedding exactly once.
    for (const core::EmbeddingRecord& candidate : candidates)
    {
        VectorScanResult result;
        result.embedding_id = candidate.embedding_id;   // Preserve embedding identity in result.
        result.content_id = candidate.content_id;       // Preserve linked content identity in result.
        result.score = ComputeScore(request, candidate);  // Compute metric-specific score.

        response.results.push_back(result);
    }

    // Sort all results so the best matches appear first.
    // Phase 1 uses full sort for simplicity and correctness.
    std::sort(response.results.begin(), response.results.end(), IsBetterResult);

    // Trim result list to top_k if more candidates were scanned.
    if (response.results.size() > request.top_k)
    {
        response.results.resize(request.top_k);
    }

    return response;
}

/**
 * @brief Computes cosine similarity between two vectors.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Cosine similarity score.
 */
float VectorScan::ComputeCosineSimilarity(const std::vector<float>& left,
                                          const std::vector<float>& right)
{
    float dot_product = 0.0F;      // Accumulates dot product.
    float left_norm = 0.0F;        // Accumulates squared norm of left vector.
    float right_norm = 0.0F;       // Accumulates squared norm of right vector.

    // Compute dot product and norms in a single pass for efficiency.
    for (std::size_t index = 0; index < left.size(); index++)
    {
        dot_product += left[index] * right[index];
        left_norm += left[index] * left[index];
        right_norm += right[index] * right[index];
    }

    // If either vector has zero norm, cosine similarity is undefined.
    // Return the lowest possible score so this candidate ranks poorly.
    if (left_norm == 0.0F || right_norm == 0.0F)
    {
        return -std::numeric_limits<float>::infinity();
    }

    return dot_product / (std::sqrt(left_norm) * std::sqrt(right_norm));
}

/**
 * @brief Computes dot product between two vectors.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Dot product score.
 */
float VectorScan::ComputeDotProduct(const std::vector<float>& left,
                                    const std::vector<float>& right)
{
    float dot_product = 0.0F;  // Accumulates dot product score.

    // Sum element-wise products across the full dimension.
    for (std::size_t index = 0; index < left.size(); index++)
    {
        dot_product += left[index] * right[index];
    }

    return dot_product;
}

/**
 * @brief Computes negative squared L2 distance between two vectors.
 *
 * @param left Left vector.
 * @param right Right vector.
 * @return float Negative squared L2 distance score.
 */
float VectorScan::ComputeNegativeL2Distance(const std::vector<float>& left,
                                            const std::vector<float>& right)
{
    float squared_distance = 0.0F;  // Accumulates squared L2 distance.

    // Compute squared L2 distance across the full dimension.
    for (std::size_t index = 0; index < left.size(); index++)
    {
        const float difference = left[index] - right[index];
        squared_distance += difference * difference;
    }

    // Return negative distance so larger score still means better match.
    return -squared_distance;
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
    // Dispatch based on the distance metric defined in the query request.
    switch (request.distance_metric)
    {
        case core::DistanceMetric::Cosine:
        {
            return ComputeCosineSimilarity(request.query_vector, candidate.vector);
        }

        case core::DistanceMetric::L2:
        {
            return ComputeNegativeL2Distance(request.query_vector, candidate.vector);
        }

        case core::DistanceMetric::DotProduct:
        {
            return ComputeDotProduct(request.query_vector, candidate.vector);
        }
    }

    // This fallback should not be reached with the current enum definition.
    // Return the lowest possible score so unknown metrics never rank well.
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
    // Higher score always ranks better in Phase 1.
    if (left.score != right.score)
    {
        return left.score > right.score;
    }

    // Break ties deterministically to keep result ordering stable.
    return left.embedding_id < right.embedding_id;
}

}  // namespace query
}  // namespace memoriadb