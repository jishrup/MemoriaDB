#include "query/vector_block_scan_executor.hpp"

#include <vector>

#include "query/vector_scan_partition.hpp"
#include "query/vector_scan_result_merger.hpp"

namespace memoriadb
{
namespace query
{

/**
 * @brief Executes a planned VectorBlock scan.
 *
 * @param request Query request.
 * @param block Contiguous vector block.
 * @param plan Vector scan execution plan.
 * @return VectorScanResponse Scan response.
 */
VectorScanResponse VectorBlockScanExecutor::Execute(const QueryRequest& request,
                                                    const VectorBlock& block,
                                                    const VectorScanPlan& plan)
{
    if (plan.strategy == VectorScanStrategy::RecordScan || plan.strategy == VectorScanStrategy::VectorBlockScan)
    {
        return VectorScan::SearchBlock(request, block);
    }

    const std::vector<VectorScanPartition> partitions = VectorScanPartitionBuilder::Build(block.vector_count, plan.worker_count);

    std::vector<VectorScanResponse> partition_responses;
    partition_responses.reserve(partitions.size());

    for (const VectorScanPartition& partition : partitions)
    {
        VectorScanResponse partition_response = VectorScan::SearchBlockPartition(request,
                                                                                 block,
                                                                                 partition.start_index,
                                                                                 partition.end_index);

        partition_responses.push_back(std::move(partition_response));
    }

    return VectorScanResultMerger::Merge(request, partition_responses);
}

}  // namespace query
}  // namespace memoriadb