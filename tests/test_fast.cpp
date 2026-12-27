#include <gtest/gtest.h>
#include "ob/order_book.hpp"
#include "ob/fast_order_book.hpp"
#include "ob/workload.hpp"
using namespace ob;
template <class Book>
static Result apply_op(Book& book, const Op& op) {
    switch (op.kind) {
        case Op::Limit:  return book.add_limit(op.id, op.side, op.price, op.qty);
        case Op::Market: return book.add_market(op.id, op.side, op.qty);
        case Op::Ioc:    return book.add_ioc(op.id, op.side, op.price, op.qty);
        case Op::Modify: return book.modify(op.id, op.price, op.qty);
        case Op::Cancel: return Result{book.cancel(op.id) ? Status::Accepted : Status::RejectedUnknownId, {}};
    }
    return {};
}
static void run(std::uint64_t seed, std::size_t n) {
    OrderBook a; FastOrderBook b(2048, n + 10);
    auto ops = generate_ops(seed, n);
    for (std::size_t i = 0; i < ops.size(); ++i) {
        Result x = apply_op(a, ops[i]); Result y = apply_op(b, ops[i]);
        ASSERT_EQ(x.status, y.status) << seed << " " << i;
        ASSERT_EQ(x.trades, y.trades) << seed << " " << i;
        ASSERT_EQ(a.best_bid(), b.best_bid()) << seed << " " << i;
        ASSERT_EQ(a.best_ask(), b.best_ask()) << seed << " " << i;
        ASSERT_EQ(a.order_count(), b.order_count()) << seed << " " << i;
        ASSERT_EQ(a.level_count(Side::Buy), b.level_count(Side::Buy)) << seed << " " << i;
        ASSERT_EQ(a.level_count(Side::Sell), b.level_count(Side::Sell)) << seed << " " << i;
        if (i % 500 == 0) { ASSERT_EQ(a.snapshot(), b.snapshot()) << seed << " " << i; }
    }
    ASSERT_EQ(a.snapshot(), b.snapshot());
}
TEST(FastVsMap, Seeds) { for (std::uint64_t s = 1; s <= 20; ++s) run(s, 20'000); }
TEST(FastVsMap, Long)  { run(999, 300'000); }
