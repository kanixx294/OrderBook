#pragma once
// Deterministic random order flow, used by BOTH the fuzz test (Week 2) and the benchmarks (Week 3).
// Same seed => same sequence, so results are reproducible. You do not need to change this file,
// but READ it: understanding the workload is part of understanding your benchmark numbers.
#include <cstdint>
#include <random>
#include <vector>
#include "ob/types.hpp"

namespace ob {

struct Op {
    enum Kind { Limit, Market, Ioc, Cancel, Modify } kind;
    OrderId id;
    Side    side;
    Price   price;   // unused for Market and Cancel
    Qty     qty;     // unused for Cancel
};

// Roughly: 50% limit, 5% market, 5% IOC, 25% cancel, 15% modify.
// Prices cluster around mid=1000 (always inside [900, 1100]), so the book builds depth and
// aggressive orders regularly cross the spread. New order ids are 1, 2, 3, ... (dense).
// Cancels/modifies pick any id issued so far, so many hit orders that are already gone: that is
// intentional, it exercises the "unknown id" paths.
inline std::vector<Op> generate_ops(std::uint64_t seed, std::size_t n) {
    std::mt19937_64 rng(seed);
    auto uni = [&](std::int64_t lo, std::int64_t hi) {   // inclusive range
        return std::uniform_int_distribution<std::int64_t>(lo, hi)(rng);
    };
    const Price mid = 1000;
    std::vector<Op> ops;
    ops.reserve(n);
    OrderId next_id = 1;
    auto pick_price = [&](Side s) -> Price {
        bool aggressive = uni(0, 9) == 0;                // 10% cross the spread
        Price off = aggressive ? uni(0, 5) : -uni(1, 15);
        return s == Side::Buy ? mid + off : mid - off;
    };
    for (std::size_t i = 0; i < n; ++i) {
        int r = static_cast<int>(uni(0, 99));
        Side s = uni(0, 1) ? Side::Buy : Side::Sell;
        if (r < 50)      ops.push_back({Op::Limit,  next_id++, s, pick_price(s), uni(1, 100)});
        else if (r < 55) ops.push_back({Op::Market, next_id++, s, 0, uni(1, 150)});
        else if (r < 60) ops.push_back({Op::Ioc,    next_id++, s, pick_price(s), uni(1, 100)});
        else if (r < 85) ops.push_back({Op::Cancel, static_cast<OrderId>(uni(1, next_id)), s, 0, 0});
        else {
            Side ms = uni(0, 1) ? Side::Buy : Side::Sell;
            ops.push_back({Op::Modify, static_cast<OrderId>(uni(1, next_id)), ms, pick_price(ms), uni(1, 100)});
        }
    }
    return ops;
}

}  // namespace ob
