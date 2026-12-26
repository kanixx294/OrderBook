// Week 2, Day 3: sanity tests for YOUR ReferenceBook (the oracle). If the oracle is wrong, the fuzz
// test is meaningless, so check it with these hand-verified cases BEFORE trusting the fuzz test.
// (ReferenceBook has a smaller API than OrderBook, so these use only snapshot()/best_bid()/best_ask().)
#include <gtest/gtest.h>
#include "ob/reference_book.hpp"

using namespace ob;
using Trades = std::vector<Trade>;
static Trade T(OrderId taker, OrderId maker, Price p, Qty q) { return Trade{taker, maker, p, q}; }
static RestingOrder R(OrderId id, Side s, Price p, Qty q)     { return RestingOrder{id, s, p, q}; }
static const Side B = Side::Buy;
static const Side S = Side::Sell;

TEST(Ref, RestsAndBestPrices) {
    ReferenceBook b;
    b.add_limit(1, B, 99, 5); b.add_limit(2, B, 100, 5); b.add_limit(3, S, 103, 5); b.add_limit(4, S, 102, 5);
    EXPECT_EQ(*b.best_bid(), 100);
    EXPECT_EQ(*b.best_ask(), 102);
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(2, B, 100, 5), R(1, B, 99, 5), R(4, S, 102, 5), R(3, S, 103, 5)}));
}
TEST(Ref, TradePriceIsMakersPrice) {
    ReferenceBook b;
    b.add_limit(1, S, 100, 5);
    EXPECT_EQ(b.add_limit(2, B, 105, 5).trades, (Trades{T(2, 1, 100, 5)}));
    EXPECT_TRUE(b.snapshot().empty());
}
TEST(Ref, SweepThenRest) {
    ReferenceBook b;
    b.add_limit(1, S, 101, 10); b.add_limit(2, S, 102, 5); b.add_limit(3, S, 103, 7);
    Result r = b.add_limit(4, B, 102, 20);
    EXPECT_EQ(r.trades, (Trades{T(4, 1, 101, 10), T(4, 2, 102, 5)}));
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(4, B, 102, 5), R(3, S, 103, 7)}));
}
TEST(Ref, TimePriorityThenPricePriority) {
    ReferenceBook b;
    b.add_limit(1, S, 100, 3); b.add_limit(2, S, 100, 4);
    EXPECT_EQ(b.add_limit(3, B, 100, 5).trades, (Trades{T(3, 1, 100, 3), T(3, 2, 100, 2)}));
    ReferenceBook c;
    c.add_limit(1, S, 101, 1); c.add_limit(2, S, 100, 1);
    EXPECT_EQ(c.add_limit(3, B, 101, 1).trades, (Trades{T(3, 2, 100, 1)}));
}
TEST(Ref, MarketAndIocNeverRest) {
    ReferenceBook b;
    b.add_limit(1, S, 101, 5);
    EXPECT_EQ(b.add_market(2, B, 10).trades, (Trades{T(2, 1, 101, 5)}));
    EXPECT_TRUE(b.snapshot().empty());
    b.add_limit(3, S, 100, 5);
    EXPECT_EQ(b.add_ioc(4, B, 100, 8).trades, (Trades{T(4, 3, 100, 5)}));
    EXPECT_TRUE(b.snapshot().empty());
}
TEST(Ref, CancelAndUnknown) {
    ReferenceBook b;
    b.add_limit(1, B, 100, 5);
    EXPECT_TRUE(b.cancel(1));
    EXPECT_FALSE(b.cancel(1));
    EXPECT_FALSE(b.cancel(77));
    EXPECT_TRUE(b.snapshot().empty());
}
TEST(Ref, Validation) {
    ReferenceBook b;
    b.add_limit(1, B, 100, 5);
    EXPECT_EQ(b.add_limit(1, S, 105, 3).status, Status::RejectedDuplicateId);
    EXPECT_EQ(b.add_limit(2, B, 100, 0).status, Status::RejectedInvalid);
    EXPECT_EQ(b.add_limit(3, B, 0, 5).status,   Status::RejectedInvalid);
    EXPECT_EQ(b.add_market(4, B, -1).status,    Status::RejectedInvalid);
    EXPECT_EQ(b.snapshot().size(), 1u);
}
TEST(Ref, ModifyKeepsOrLosesPriority) {
    ReferenceBook b;
    b.add_limit(1, S, 100, 5); b.add_limit(2, S, 100, 5);
    EXPECT_EQ(b.modify(1, 100, 2).status, Status::Accepted);                     // decrease: keeps priority
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(1, S, 100, 2), R(2, S, 100, 5)}));
    EXPECT_EQ(b.modify(1, 100, 9).status, Status::Accepted);                     // increase: goes to the back
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(2, S, 100, 5), R(1, S, 100, 9)}));
}
TEST(Ref, ModifyCanCrossAndTrade) {
    ReferenceBook b;
    b.add_limit(1, B, 99, 5); b.add_limit(2, S, 100, 5);
    Result r = b.modify(1, 100, 5);
    EXPECT_EQ(r.trades, (Trades{T(1, 2, 100, 5)}));
    EXPECT_TRUE(b.snapshot().empty());
    EXPECT_EQ(b.modify(42, 100, 5).status, Status::RejectedUnknownId);
}
