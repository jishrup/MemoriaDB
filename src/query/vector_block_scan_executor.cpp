#include "query/vector_block_scan_executor.hpp"

#include <future>
#include <vector>

#include "query/vector_scan_partition.hpp"
#include "query/vector_scan_result_merger.hpp"

namespace memoriadb
{
namespace query
{
namespace
{

/**
 * @brief Executes partitioned VectorBlock scan sequentially.
 *
 * @param request Query request.
 * @param block Contiguous vector block.
 * @param partitions Scan partitions.
 * @return VectorScanResponse Merged scan response.
 */
VectorScanResponse ExecutePartitionsSequentially(const QueryRequest& request,
                                                 const VectorBlock& block,
                                                 const std::vector<VectorScanPartition>& partitions)
{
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

/**
 * @brief Executes partitioned VectorBlock scan in parallel.
 *
 * @param request Query request.
 * @param block Contiguous vector block.
 * @param partitions Scan partitions.
 * @return VectorScanResponse Merged scan response.
 */
VectorScanResponse ExecutePartitionsInParallel(const QueryRequest& request,
                                               const VectorBlock& block,
                                               const std::vector<VectorScanPartition>& partitions)
{
    std::vector<std::future<VectorScanResponse>> futures;
    futures.reserve(partitions.size());

    for (const VectorScanPartition& partition : partitions)
    {
        futures.push_back(std::async(std::launch::async, [&request, &block, partition]() 
                                                         {
                                                            return VectorScan::SearchBlockPartition(request,
                                                                                                    block,
                                                                                                    partition.start_index,
                                                                                                    partition.end_index);
                                                         }));
    }

    std::vector<VectorScanResponse> partition_responses;
    partition_responses.reserve(futures.size());

    for (std::future<VectorScanResponse>& future : futures)
    {
        partition_responses.push_back(future.get());
    }

    return VectorScanResultMerger::Merge(request, partition_responses);
}

}  // namespace

/**
 * @brief Executes a planned VectorBlock scan.
 *
 * RecordScan and VectorBlockScan both use the direct block path for now.
 * ParallelVectorBlockScan uses partitioned parallel execution when more than
 * one worker is planned.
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
    if (plan.strategy == VectorScanStrategy::RecordScan ||
        plan.strategy == VectorScanStrategy::VectorBlockScan ||
        plan.worker_count <= 1)
    {
        return VectorScan::SearchBlock(request, block);
    }

    const std::vector<VectorScanPartition> partitions = VectorScanPartitionBuilder::Build(block.vector_count, plan.worker_count);

    if (partitions.empty())
    {
        VectorScanResponse response;
        response.status = core::Status::Ok();

        return response;
    }

    return ExecutePartitionsInParallel(request, block, partitions);
}

}  // namespace query
}  // namespace memoriadb