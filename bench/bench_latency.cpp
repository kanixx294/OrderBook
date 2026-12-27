// Week 3: throughput + latency percentiles with plain std::chrono (no external library).
// Usage:  ./bench_latency [num_ops]      (default 1,000,000)
// Build in Release mode only. Run it 5 times and look at the spread, not one number.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "ob/order_book.hpp"
#include "ob/workload.hpp"
// Week 3: once you create include/ob/fast_order_book.hpp and src/fast_order_book.cpp, CMake defines
// OB_HAVE_FAST automatically and the second benchmark below is compiled in.
#ifdef OB_HAVE_FAST
#include "ob/fast_order_book.hpp"
#endif

using namespace ob;
using Clock = std::chrono::steady_clock;

template <class Book>
static void apply_op(Book& book, const Op& op) {
    switch (op.kind) {
        case Op::Limit:  book.add_limit(op.id, op.side, op.price, op.qty); break;
        case Op::Market: book.add_market(op.id, op.side, op.qty); break;
        case Op::Ioc:    book.add_ioc(op.id, op.side, op.price, op.qty); break;
        case Op::Modify: book.modify(op.id, op.price, op.qty); break;
        case Op::Cancel: book.cancel(op.id); break;
    }
}

template <class Book>
static void run(const char* name, Book& book, const std::vector<Op>& ops) {
    std::vector<double> lat;  lat.reserve(ops.size());
    auto t0 = Clock::now();
    for (const Op& op : ops) {
        auto a = Clock::now();
        apply_op(book, op);
        auto b = Clock::now();
        lat.push_back(std::chrono::duration<double, std::nano>(b - a).count());
    }
    double secs = std::chrono::duration<double>(Clock::now() - t0).count();
    std::sort(lat.begin(), lat.end());
    auto pct = [&](double p) { return lat[static_cast<std::size_t>(p * (lat.size() - 1))]; };
    std::printf("%-12s ops/sec=%.2fM  p50=%.0fns  p99=%.0fns  p99.9=%.0fns  max=%.0fns\n",
                name, ops.size() / secs / 1e6, pct(0.50), pct(0.99), pct(0.999), lat.back());
}

int main(int argc, char** argv) {
    std::size_t n = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1'000'000;
    std::vector<Op> ops = generate_ops(42, n);        // generated ONCE, outside the timed region
    { OrderBook b; run("map+list", b, ops); }
#ifdef OB_HAVE_FAST
    { FastOrderBook b(2048, n + 10); run("fast", b, ops); }
#endif
    // Note: the timer calls themselves cost roughly 20-40ns per operation. Compare versions
    // with each other; do not quote the absolute numbers as "the engine's latency".
}
