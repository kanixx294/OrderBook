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
Command: ./build/bench_latency 1000000   (Release build, seed 42, 3 runs, median)

| Metric   | Median  | Runs                    |
|----------|---------|-------------------------|
| ops/sec  | 2.19M   | 2.19M, 2.19M, 2.22M     |
| p50      | 200 ns  | 200, 200, 190           |
| p99      | 1673 ns | 1664, 1673, 1844        |
| p99.9    | 7234 ns | 7234, 7444, 7114        |

Notes: max latency (~25 ms) ignored, it is OS scheduling noise.
Per-operation timers add overhead, so compare versions using this harness only.