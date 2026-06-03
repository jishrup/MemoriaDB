#include "query/vector_scan_result_merger.hpp"

#include <algorithm>

namespace memoriadb
{
namespace query
{
namespace
{

/**
 * @brief Returns true if the left result should rank ahead of the right result.
 *
 * @param left Left result.
 * @param right Right result.
 * @return true If left result should rank ahead.
 * @return false Otherwise.
 */
bool IsBetterResult(const VectorScanResult& left,
                    const VectorScanResult& right)
{
    if (left.score != right.score)
    {
        return left.score > right.score;
    }

    return left.embedding_id < right.embedding_id;
}

}  // namespace

/**
 * @brief Merges multiple vector scan responses into one ranked response.
 *
 * @param request Query request containing top-k.
 * @param partition_responses Partition-local scan responses.
 * @return VectorScanResponse Final merged scan response.
 */
VectorScanResponse VectorScanResultMerger::Merge(const QueryRequest& request,
                                                 const std::vector<VectorScanResponse>& partition_responses)
{
    VectorScanResponse merged_response;
    merged_response.status = core::Status::Ok();

    if (request.top_k == 0 || partition_responses.empty())
    {
        return merged_response;
    }

    for (const VectorScanResponse& partition_response : partition_responses)
    {
        if (!partition_response.status.IsOk())
        {
            merged_response.status = partition_response.status;
            return merged_response;
        }

        for (const VectorScanResult& result : partition_response.results)
        {
            merged_response.results.push_back(result);
        }
    }

    std::sort(merged_response.results.begin(),
              merged_response.results.end(),
              IsBetterResult);

    if (merged_response.results.size() > request.top_k)
    {
        merged_response.results.resize(request.top_k);
    }

    return merged_response;
}

}  // namespace query
}  // namespace memoriadb