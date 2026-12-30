## Bugs found
1. modify() used a dangling reference
   - Symptom: AddressSanitizer reported heap-use-after-free in Modify tests
   - Cause: `Loc& loc = index[id]` kept a reference into the hash map, then cancel() erased that entry
   - Fix: copy it: `Loc loc = index[id];`
   - Found by: sanitizer run
2. Name collision with std::apply
   - Symptom: tests_fuzz failed to compile
   - Cause: `using namespace std;` in a header made std::apply visible
   - Fix: renamed helper to apply_op, removed the using-directive from the header
   - Found by: compiler

## Baseline benchmark (v1)
Version: v1, std::map + std::list + std::unordered_map
Command: ./build/bench_latency 1000000   (Release build, seed 42, 5 runs, median)

| Metric  | Median  | Runs                                |
|---------|---------|-------------------------------------|
| ops/sec | 2.47M   | 2.70M, 2.33M, 2.47M, 2.57M, 2.42M   |
| p50     | 170 ns  | 170, 180, 161, 160, 170             |
| p99     | 1433 ns | 1453, 1433, 1603, 1383, 1413        |
| p99.9   | 7263 ns | 5872, 7625, 7444, 7093, 7263        |

Notes: max latency (~23–25 ms) ignored, it is OS scheduling noise.
Per-operation timers add overhead, so compare versions using this harness only.

## Profiling (v1, Callgrind, 100k ops)
Command: `valgrind --tool=callgrind ./build-prof/bench_latency 100000`

Top 3 OrderBook hotspots (by instruction reads):
1. **Allocator (`malloc`, `free`, `operator new`, `_int_malloc`, `_int_free_merge_chunk`)** — ~15.4% combined. Supports hypothesis that per-order heap allocation for `std::list`/`std::map`/`std::unordered_map` nodes is the biggest cost.
2. **Hash table (`std::unordered_map` `operator[]`, `find`, `erase`)** — ~6.6%–7.6% combined. Supports hypothesis that node-based hash lookups add substantial overhead on every submit/cancel.
3. **OrderBook match/book logic (`submit`, `rest`, `add_limit`, `cancel`)** — ~6.8% combined (plus `std::map` / `stl_tree.h` at ~2.2%). Supports hypothesis that the matching loop and tree rebalancing/lookup are measurable hot paths.

## Benchmark (v2): FastOrderBook
Version: v2,  flat id index vector instead of unordered_map
Command: ./build/bench_latency 1000000   (Release build, seed 42, 5 runs, median)

| Metric  | Median  | Runs                                | vs v1 baseline |
|---------|---------|-------------------------------------|----------------|
| ops/sec | 4.70M   | 4.49M, 4.70M, 4.65M, 4.76M, 4.77M   | 1.90x          |
| p50     | 120 ns  | 120, 120, 120, 111, 111             | -29%           |
| p99     | 672 ns  | 692, 672, 682, 652, 671             | -53%           |
| p99.9   | 1032 ns | 1192, 1012, 1092, 981, 1032         | -86%           |

Limit added: ids must be in 1..max_orders.

## Benchmark (v3): FastOrderBook with pooled intrusive lists
Version: v3, preallocated node pool with index-linked FIFO lists instead of std::list
Command: ./build/bench_latency 1000000   (Release build, seed 42, 5 runs, median)

| Metric  | Median  | Runs                                | vs v1 (2.47M, 170 ns) | vs v2 |
|---------|---------|-------------------------------------|-----------------------|-------|
| ops/sec | 6.68M   | 6.74M, 6.53M, 6.35M, 6.68M, 6.74M   | 2.70x                 | 1.42x |
| p50     | 71 ns   | 71, 80, 80, 71, 71                  | -58%                  | -41%  |
| p99     | 461 ns  | 461, 461, 481, 451, 451             | -68%                  | -31%  |
| p99.9   | 922 ns  | 1102, 922, 851, 892, 982            | -87%                  | -11%  |

Limits: ids in 1..max_orders; pool capacity max_orders.

## Benchmark (v4): FastOrderBook with flat price-level arrays
Version: v4, flat price-indexed `levels[2]` arrays + `best[2]` + `level_counts[2]` instead of `std::map`
Command: ./build/bench_latency 1000000   (Release build, seed 42, 5 runs, median)

| Metric  | Median  | Runs                                | vs v1 (2.47M, 170 ns) | vs v3 (6.68M, 71 ns) |
|---------|---------|-------------------------------------|-----------------------|----------------------|
| ops/sec | 6.75M   | 6.44M, 5.93M, 6.80M, 6.81M, 6.75M   | 2.73x                 | 1.01x                |
| p50     | 71 ns   | 71, 80, 70, 71, 71                  | -58%                  | 0%                   |
| p99     | 431 ns  | 471, 541, 431, 431, 431             | -70%                  | -7%                  |
| p99.9   | 771 ns  | 771, 902, 802, 712, 712             | -89%                  | -16%                 |

Limits: ids in 1..max_orders; pool capacity max_orders (full pool rejects limit orders with `RejectedInvalid` before matching); prices in 1..max_price.
Notes: `ops/sec` and `p50` are nearly unchanged vs v3 because `std::map` (`stl_tree.h`) was only ~2.2% in Callgrind and fit in cache for the 900..1100 range; the flat array mainly improves tail latency (`p99` -7%, `p99.9` -16%) by removing tree-node pointer chasing and rebalancing.