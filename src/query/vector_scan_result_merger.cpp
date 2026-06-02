#include "query/vector_scan_result_merger.hpp"

#include <algorithm>

namespace memoriadb
{
namespace query
{
namespace
{

/**
 * @brief Returns true if left result should rank ahead of right result.
 *
 * @param left Left result.
 * @param right Right result.
 * @return true If left is better.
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
 * @brief Merges multiple partition result sets into one globally ranked top-k result set.
 *
 * @param partition_results Partition-local scan responses.
 * @param top_k Maximum number of global results to return.
 * @return VectorScanResponse Merged scan response.
 */
VectorScanResponse VectorScanResultMerger::Merge(const std::vector<VectorScanResponse>& partition_results,
                                                 std::uint32_t top_k)
{
    VectorScanResponse merged_response;
    merged_response.status = core::Status::Ok();

    if (top_k == 0)
    {
        return merged_response;
    }

    for (const VectorScanResponse& partition_response : partition_results)
    {
        if (!partition_response.status.IsOk())
        {
            merged_response.status = partition_response.status;
            return merged_response;
        }

        merged_response.results.insert(merged_response.results.end(),
                                       partition_response.results.begin(),
                                       partition_response.results.end());
    }

    std::sort(merged_response.results.begin(),
              merged_response.results.end(),
              IsBetterResult);

    if (merged_response.results.size() > top_k)
    {
        merged_response.results.resize(top_k);
    }

    return merged_response;
}

}  // namespace query
}  // namespace memoriadb