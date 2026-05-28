# MemoriaDB Phase 2 Progress Report
## File-Backed Storage Optimization and SIMD Distance Kernel Improvements

## Completed Milestone 1A: Real Batched Append Infrastructure

MemoriaDB now supports real batched append writes across all file-backed stores:

- `AppendOnlyFileContentStore`
- `AppendOnlyFileEmbeddingStore`
- `AppendOnlyFileRelationshipStore`

The write path now separates append-time durability from explicit flush boundaries.

This fixed the earlier issue where buffering existed structurally, but every append still caused the write buffer to be drained immediately.

Current write flow:

AppendRecord
    ↓
Serialize record payload
    ↓
SegmentWriteBuffer::Append()
    ↓
Buffered in memory
    ↓
Explicit Flush()
    ↓
Durable file write

## Completed Milestone 1B: Low-Copy Embedding Serialization

Embedding serialization/deserialization was optimized by replacing stream-based conversions with direct byte-buffer access.

Previous implementation:

ostringstream / istringstream
std::string intermediate buffers
vector<uint8_t> copies

Optimized implementation:

ByteBufferWriter
ByteBufferReader
direct vector<uint8_t> serialization/deserialization

This optimization reduced unnecessary memory copies in the embedding serialization and deserialization paths.

## Completed Milestone 2A: SIMD-Dispatched Cosine Distance Kernel

MemoriaDB now includes a SIMD-dispatched cosine similarity path inside the query distance kernel.

The distance computation path was refactored so that:

VectorScan
    ↓
DistanceKernel
    ↓
Scalar or SIMD cosine implementation

This keeps `VectorScan` focused on candidate scanning, score dispatch, sorting, and top-k trimming, while `DistanceKernel` owns low-level vector math.

Current SIMD behavior:

ARM NEON available
    ↓
use NEON cosine similarity implementation

ARM NEON unavailable
    ↓
use scalar cosine similarity fallback

The scalar implementation remains the portable baseline and correctness reference.

## Benchmark Environment Note

All benchmark numbers shown below were measured using:

Debug builds

Google Benchmark on macOS/Apple Silicon may print warnings such as:

Unable to determine clock rate from sysctl: hw.cpufrequency
Failed to set thread affinity

These warnings affect benchmark metadata and thread-affinity reporting, not the measured benchmark execution times.

Further improvements are expected once optimized Release builds are benchmarked.

## File-Backed End-to-End Benchmark Improvement

The most important file-backed benchmark improvement was observed in:

FileBackedEndToEndBenchmark/10000/512

Performance progression:

Before batching work:                         ~181 ms
After real batching infrastructure:           ~161 ms
After low-copy serialization/deserialization: ~109 ms

This represents a major improvement in file-backed end-to-end execution performance.

## Distance Kernel Benchmark Improvement

A standalone distance kernel benchmark was added to isolate vector math cost from scan, sorting, and query execution overhead.

### Cosine Similarity Kernel

DistanceKernelCosineScalarBenchmark/512:   ~458 ns
DistanceKernelCosineDispatchBenchmark/512: ~115 ns

Approximate improvement:

~4.0x faster

### Full Cosine Kernel Results

Scalar cosine / 128:    ~95.4 ns
SIMD cosine / 128:      ~20.1 ns

Scalar cosine / 512:    ~458 ns
SIMD cosine / 512:      ~115 ns

Scalar cosine / 1024:   ~937 ns
SIMD cosine / 1024:     ~276 ns

Scalar cosine / 1536:   ~1429 ns
SIMD cosine / 1536:     ~440 ns

## Vector Scan Benchmark Improvement

The SIMD-dispatched cosine path also improved the full vector scan benchmark.

### 10K Records / 512 Dimensions

Before SIMD cosine dispatch: ~4.58 ms
After SIMD cosine dispatch:  ~1.24 ms

Approximate improvement:

~3.7x faster

### Full Vector Scan Results After SIMD Dispatch

VectorScanBenchmark/1000/128:    ~24.2 µs
VectorScanBenchmark/10000/128:   ~244.9 µs
VectorScanBenchmark/10000/512:   ~1.24 ms
VectorScanBenchmark/50000/512:   ~6.04 ms

## Experimental Phase 2B Prefetch Evaluation

After SIMD cosine optimization, an experimental vector scan prefetch path was tested.

The goal was to check whether prefetching upcoming candidate vectors could reduce memory-access stalls during exact scan execution.

### Hardcoded Prefetch Distance Evaluation

The first experiment used:

prefetch_distance = 4

Benchmark results:

VectorScanBenchmark/1000/128:             ~24.8 µs
VectorScanBenchmark/10000/128:            ~255.2 µs
VectorScanBenchmark/10000/512:            ~1.23 ms
VectorScanBenchmark/50000/512:            ~5.78 ms
VectorScanLargeWorkingSetBenchmark/100000/512: ~17.89 ms

Observation:

Small or inconsistent improvement.
No clear benefit across all workloads.

### Cache-Line-Aware Prefetch Distance Evaluation

The second experiment used a cache-line-aware heuristic based on:

vector dimension
cache line size
cache lines per vector

Benchmark results:

VectorScanBenchmark/1000/128:             ~31.1 µs
VectorScanBenchmark/10000/128:            ~257.5 µs
VectorScanBenchmark/10000/512:            ~1.23 ms
VectorScanBenchmark/50000/512:            ~5.79 ms
VectorScanLargeWorkingSetBenchmark/100000/512: ~19.14 ms

Observation:

The adaptive prefetch heuristic did not improve performance and regressed some workloads.

### Final Post-Prefetch Baseline

The experimental prefetch path was removed from `VectorScan`.

Final benchmark results after removing prefetch:

VectorScanBenchmark/1000/128:             ~25.2 µs
VectorScanBenchmark/10000/128:            ~252.8 µs
VectorScanBenchmark/10000/512:            ~1.24 ms
VectorScanBenchmark/50000/512:            ~5.96 ms
VectorScanLargeWorkingSetBenchmark/100000/512: ~18.52 ms

Conclusion:

Manual vector prefetching is not currently justified.
SystemConfig hardware topology detection remains useful for future cache-aware planning, but VectorScan should not use prefetching until a stronger layout-oriented optimization is introduced.

## Bounded Top-K Vector Scan Optimization

After SIMD cosine optimization and prefetch evaluation, VectorScan was updated to avoid materializing every candidate result before ranking.

Previous behavior:

scan all candidates
store all scan results
sort all scan results
resize to top_k

Optimized behavior:

scan all candidates
keep only best top_k results in bounded heap
sort only final top_k results

This reduces temporary result storage, full-result sorting cost, and scan-side memory pressure.

Benchmark Results

VectorScanBenchmark/1000/128:             ~25.2 µs → ~23.2 µs
VectorScanBenchmark/10000/128:            ~252.8 µs → ~228.9 µs
VectorScanBenchmark/10000/512:            ~1.24 ms → ~1.26 ms
VectorScanBenchmark/50000/512:            ~5.96 ms → ~5.90 ms
VectorScanLargeWorkingSetBenchmark/100000/512: ~18.52 ms → ~13.08 ms

## Contiguous VectorBlock Scan Execution

After bounded top-k optimization, Phase 2B introduced a contiguous scan-oriented vector layout through `VectorBlock`.

The goal was to reduce:

- pointer chasing
- fragmented vector access
- temporary vector allocations
- row-copy overhead during exact vector scan

Previous scan path:

EmbeddingRecord
    ↓
std::vector<float>
    ↓
scalar/SIMD cosine dispatch

New scan-oriented layout:

VectorBlock
    ↓
contiguous vector_data buffer
    ↓
raw-pointer SIMD cosine dispatch

This separates:

storage layout
from
scan execution layout

without changing the underlying append-only storage architecture.

### Initial Scalar Pointer Block Scan

The first `VectorBlock` scan implementation still used scalar pointer kernels.

Benchmark results:

VectorBlockScanBenchmark/10000/512:  ~47.1 ms
VectorBlockScanBenchmark/50000/512: ~238.5 ms
VectorBlockScanBenchmark/100000/512: ~472.2 ms

Observation:

The contiguous layout alone was not sufficient because the scan path still bypassed SIMD dispatch.

### Final SIMD-Dispatched VectorBlock Scan

`VectorScan::SearchBlock()` was updated to use raw-pointer SIMD cosine dispatch.

Final benchmark results:

VectorBlockScanBenchmark/10000/512:   ~1.29 ms
VectorBlockScanBenchmark/50000/512:   ~6.40 ms
VectorBlockScanBenchmark/100000/512: ~12.85 ms

Improvement progression:

100K / 512:
~472.2 ms → ~12.85 ms

Approximate improvement:

~36x faster

Observation:

The major improvement came from combining:

- contiguous vector layout
- copy-free raw-pointer scan execution
- SIMD-dispatched cosine kernels

This confirms that memory layout and scan execution strategy are tightly coupled after SIMD optimization becomes efficient.

### Architectural Significance

This establishes the initial Phase 2B scan-oriented execution foundation for:

- cache-aware vector scan execution
- future parallel scan partitioning
- future NUMA-aware execution
- future block-oriented query execution
- future machine-specific scan tuning

The underlying append-only storage architecture remains unchanged.

`VectorBlock` currently acts as a scan-side execution optimization layer only.

## Interpretation

The latest benchmark results indicate that:

- batching is now real and measurable
- serialization overhead has been significantly reduced
- file-backed execution performance improved substantially
- storage flush overhead is no longer the dominant bottleneck
- serialization copies are no longer the dominant bottleneck
- scalar vector distance computation was a major bottleneck
- SIMD-dispatched cosine similarity significantly reduces vector scan cost
- distance kernel optimization directly translates into faster exact vector search
- experimental prefetching did not produce consistent gains after SIMD optimization
- VectorScan was reverted to the clean SIMD distance path without prefetch overhead
- hardware topology detection remains available for future cache-aware planning
- the next Phase 2B work should focus on layout-oriented scan improvements rather than manual prefetching
- reducing full result materialization and global sorting improves larger exact vector scan workloads
- contiguous scan-oriented vector layouts significantly reduce exact vector scan overhead
- SIMD efficiency depends heavily on memory layout and copy-free execution paths
- separating storage layout from scan execution layout enables future hardware-aware optimizations

## Next Milestone

Next Phase 2 target:

Milestone 2B: layout-oriented contiguous vector scan execution

Initial optimization target:

Reduce memory-layout and candidate-scan overhead after SIMD cosine optimization

Future optimization milestones:

2B: layout-oriented contiguous vector scan execution
2C: cache-aware and parallel vector scan execution
2D: NUMA-aware scan execution