// Week 3: Google Benchmark version (optional, nicer statistics and repetition support).
#include <benchmark/benchmark.h>
#include "ob/order_book.hpp"
#include "ob/workload.hpp"

using namespace ob;

static void BM_MapBook_MixedWorkload(benchmark::State& state) {
    const std::size_t n = static_cast<std::size_t>(state.range(0));
    std::vector<Op> ops = generate_ops(42, n);
    for (auto _ : state) {
        OrderBook book;                                   // fresh book each iteration
        for (const Op& op : ops) {
            switch (op.kind) {
                case Op::Limit:  benchmark::DoNotOptimize(book.add_limit(op.id, op.side, op.price, op.qty)); break;
                case Op::Market: benchmark::DoNotOptimize(book.add_market(op.id, op.side, op.qty)); break;
                case Op::Ioc:    benchmark::DoNotOptimize(book.add_ioc(op.id, op.side, op.price, op.qty)); break;
                case Op::Modify: benchmark::DoNotOptimize(book.modify(op.id, op.price, op.qty)); break;
                case Op::Cancel: benchmark::DoNotOptimize(book.cancel(op.id)); break;
            }
        }
    }
    state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * static_cast<std::int64_t>(n));
}
BENCHMARK(BM_MapBook_MixedWorkload)->Arg(200'000)->Unit(benchmark::kMillisecond);

BENCHMARK_MAIN();
