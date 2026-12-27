// Week 2, Day 5: differential fuzz test.
// Feed the SAME random operations to the real OrderBook and to the brute-force ReferenceBook.
// After EVERY operation the Results (status + trades) and best bid/ask must be identical.
// Every 500 operations (and at the end) the complete book contents must be identical too.
// If this test ever fails, print the seed + operation index it reports and debug that sequence.
#include <gtest/gtest.h>
#include "ob/order_book.hpp"
#include "ob/reference_book.hpp"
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

static void run_fuzz(std::uint64_t seed, std::size_t n) {
    OrderBook real;
    ReferenceBook ref;
    auto ops = generate_ops(seed, n);
    for (std::size_t i = 0; i < ops.size(); ++i) {
        Result a = apply_op(real, ops[i]);
        Result b = apply_op(ref, ops[i]);
        ASSERT_EQ(a.status, b.status) << "seed=" << seed << " op#" << i;
        ASSERT_TRUE(real.check_invariants()) << "seed=" << seed << " op#" << i;
        ASSERT_EQ(a.trades, b.trades) << "seed=" << seed << " op#" << i;
        ASSERT_TRUE(real.check_invariants()) << "seed=" << seed << " op#" << i;
        ASSERT_EQ(real.best_bid(), ref.best_bid()) << "seed=" << seed << " op#" << i;
        ASSERT_TRUE(real.check_invariants()) << "seed=" << seed << " op#" << i;
        ASSERT_EQ(real.best_ask(), ref.best_ask()) << "seed=" << seed << " op#" << i;
        ASSERT_TRUE(real.check_invariants()) << "seed=" << seed << " op#" << i;
        if (i % 500 == 0) {
            ASSERT_EQ(real.snapshot(), ref.snapshot()) << "seed=" << seed << " op#" << i;
        }
    }
    ASSERT_EQ(real.snapshot(), ref.snapshot()) << "seed=" << seed << " (final)";
}

TEST(Fuzz, SmallSeeds)  { for (std::uint64_t s = 1; s <= 20; ++s) run_fuzz(s, 5'000); }
TEST(Fuzz, LongRun)     { run_fuzz(369, 30000); }   // the O(n) oracle is slow; raise this once everything passes
