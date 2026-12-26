// Week 1 + 2 unit tests. Read each test as a tiny specification of the rules.
#include <gtest/gtest.h>
#include "ob/order_book.hpp"

using namespace ob;
using Trades = std::vector<Trade>;

static Trade T(OrderId taker, OrderId maker, Price p, Qty q) { return Trade{taker, maker, p, q}; }
static RestingOrder R(OrderId id, Side s, Price p, Qty q)     { return RestingOrder{id, s, p, q}; }
static const Side B = Side::Buy;
static const Side S = Side::Sell;

// ---------- basic resting ----------
TEST(Basic, EmptyBook) {
    OrderBook b;
    EXPECT_FALSE(b.best_bid().has_value());
    EXPECT_FALSE(b.best_ask().has_value());
    EXPECT_EQ(b.order_count(), 0u);
    EXPECT_EQ(b.qty_at(B, 100), 0);
}

TEST(Basic, RestingBuy) {
    OrderBook b;
    Result r = b.add_limit(1, B, 100, 10);
    EXPECT_EQ(r.status, Status::Accepted);
    EXPECT_TRUE(r.trades.empty());
    ASSERT_TRUE(b.best_bid().has_value());
    EXPECT_EQ(*b.best_bid(), 100);
    EXPECT_FALSE(b.best_ask().has_value());
    EXPECT_EQ(b.qty_at(B, 100), 10);
    EXPECT_EQ(b.order_count(), 1u);
}

TEST(Basic, BestBidIsHighestBestAskIsLowest) {
    OrderBook b;
    b.add_limit(1, B, 98, 1);  b.add_limit(2, B, 100, 1);  b.add_limit(3, B, 99, 1);
    b.add_limit(4, S, 105, 1); b.add_limit(5, S, 103, 1);  b.add_limit(6, S, 104, 1);
    EXPECT_EQ(*b.best_bid(), 100);
    EXPECT_EQ(*b.best_ask(), 103);
    EXPECT_EQ(b.level_count(B), 3u);
    EXPECT_EQ(b.level_count(S), 3u);
}

TEST(Basic, SameLevelAggregatesQty) {
    OrderBook b;
    b.add_limit(1, B, 100, 10);
    b.add_limit(2, B, 100, 5);
    EXPECT_EQ(b.qty_at(B, 100), 15);
    EXPECT_EQ(b.level_count(B), 1u);
    EXPECT_EQ(b.order_count(), 2u);
}

TEST(Basic, NonCrossingOrdersDoNotMatch) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    Result r = b.add_limit(2, B, 99, 5);
    EXPECT_TRUE(r.trades.empty());
    EXPECT_EQ(*b.best_bid(), 99);
    EXPECT_EQ(*b.best_ask(), 100);
}

// ---------- matching ----------
TEST(Match, ExactFullMatch) {
    OrderBook b;
    b.add_limit(1, S, 100, 10);
    Result r = b.add_limit(2, B, 100, 10);
    EXPECT_EQ(r.trades, (Trades{T(2, 1, 100, 10)}));
    EXPECT_EQ(b.order_count(), 0u);
    EXPECT_FALSE(b.best_ask().has_value());
    EXPECT_FALSE(b.best_bid().has_value());
}

TEST(Match, TradePriceIsMakersPrice) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    Result r = b.add_limit(2, B, 105, 5);        // willing to pay 105, but trades at 100
    EXPECT_EQ(r.trades, (Trades{T(2, 1, 100, 5)}));
    // Same for a sell hitting a bid:
    b.add_limit(3, B, 100, 5);
    Result r2 = b.add_limit(4, S, 95, 5);        // willing to accept 95, trades at 100
    EXPECT_EQ(r2.trades, (Trades{T(4, 3, 100, 5)}));
}

TEST(Match, TakerPartiallyFilledRemainderRests) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    Result r = b.add_limit(2, B, 100, 8);
    EXPECT_EQ(r.trades, (Trades{T(2, 1, 100, 5)}));
    EXPECT_FALSE(b.best_ask().has_value());
    EXPECT_EQ(*b.best_bid(), 100);
    EXPECT_EQ(b.qty_at(B, 100), 3);
}

TEST(Match, MakerPartiallyFilledStaysAtFront) {
    OrderBook b;
    b.add_limit(1, S, 100, 10);
    Result r = b.add_limit(2, B, 100, 4);
    EXPECT_EQ(r.trades, (Trades{T(2, 1, 100, 4)}));
    EXPECT_EQ(b.qty_at(S, 100), 6);
    EXPECT_EQ(b.order_count(), 1u);
}

TEST(Match, SweepsMultipleLevelsThenRests) {
    OrderBook b;
    b.add_limit(1, S, 101, 10);
    b.add_limit(2, S, 102, 5);
    b.add_limit(3, S, 103, 7);
    Result r = b.add_limit(4, B, 102, 20);       // can pay up to 102: eats 101 and 102, not 103
    EXPECT_EQ(r.trades, (Trades{T(4, 1, 101, 10), T(4, 2, 102, 5)}));
    EXPECT_EQ(*b.best_bid(), 102);               // remaining 5 rests as a bid at 102
    EXPECT_EQ(b.qty_at(B, 102), 5);
    EXPECT_EQ(*b.best_ask(), 103);
    EXPECT_EQ(b.qty_at(S, 103), 7);
    EXPECT_EQ(b.level_count(S), 1u);             // emptied levels must be removed
}

TEST(Match, SellSweepsBidsMirrorImage) {
    OrderBook b;
    b.add_limit(1, B, 99, 10);
    b.add_limit(2, B, 98, 5);
    b.add_limit(3, B, 97, 7);
    Result r = b.add_limit(4, S, 98, 20);
    EXPECT_EQ(r.trades, (Trades{T(4, 1, 99, 10), T(4, 2, 98, 5)}));
    EXPECT_EQ(*b.best_ask(), 98);
    EXPECT_EQ(b.qty_at(S, 98), 5);
    EXPECT_EQ(*b.best_bid(), 97);
}

TEST(Match, TimePriorityWithinLevel) {
    OrderBook b;
    b.add_limit(1, S, 100, 3);
    b.add_limit(2, S, 100, 4);
    Result r = b.add_limit(3, B, 100, 5);
    EXPECT_EQ(r.trades, (Trades{T(3, 1, 100, 3), T(3, 2, 100, 2)}));
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(2, S, 100, 2)}));
}

TEST(Match, PricePriorityBeatsTimePriority) {
    OrderBook b;
    b.add_limit(1, S, 101, 1);                   // arrived first but worse price
    b.add_limit(2, S, 100, 1);                   // arrived later, better price
    Result r = b.add_limit(3, B, 101, 1);
    EXPECT_EQ(r.trades, (Trades{T(3, 2, 100, 1)}));
}

// ---------- market and IOC ----------
TEST(Market, SweepsAndNeverRests) {
    OrderBook b;
    b.add_limit(1, S, 101, 10);
    b.add_limit(2, S, 102, 5);
    Result r = b.add_market(3, B, 12);
    EXPECT_EQ(r.status, Status::Accepted);
    EXPECT_EQ(r.trades, (Trades{T(3, 1, 101, 10), T(3, 2, 102, 2)}));
    EXPECT_EQ(b.qty_at(S, 102), 3);
    EXPECT_FALSE(b.best_bid().has_value());
}

TEST(Market, InsufficientLiquidityRemainderDropped) {
    OrderBook b;
    b.add_limit(1, S, 101, 5);
    Result r = b.add_market(2, B, 10);
    EXPECT_EQ(r.status, Status::Accepted);
    EXPECT_EQ(r.trades, (Trades{T(2, 1, 101, 5)}));
    EXPECT_EQ(b.order_count(), 0u);              // the unfilled 5 is NOT resting
}

TEST(Market, EmptyBookIsAcceptedWithNoTrades) {
    OrderBook b;
    Result r = b.add_market(1, S, 10);
    EXPECT_EQ(r.status, Status::Accepted);
    EXPECT_TRUE(r.trades.empty());
    EXPECT_EQ(b.order_count(), 0u);
}

TEST(Ioc, MatchesThenDiscardsRemainder) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    Result r = b.add_ioc(2, B, 100, 8);
    EXPECT_EQ(r.trades, (Trades{T(2, 1, 100, 5)}));
    EXPECT_FALSE(b.best_bid().has_value());
    EXPECT_EQ(b.order_count(), 0u);
}

TEST(Ioc, NonCrossingDoesNothing) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    Result r = b.add_ioc(2, B, 99, 5);
    EXPECT_EQ(r.status, Status::Accepted);
    EXPECT_TRUE(r.trades.empty());
    EXPECT_FALSE(b.best_bid().has_value());
    EXPECT_EQ(b.qty_at(S, 100), 5);
}

// ---------- cancel ----------
TEST(Cancel, RemovesRestingOrder) {
    OrderBook b;
    b.add_limit(1, B, 100, 10);
    EXPECT_TRUE(b.cancel(1));
    EXPECT_EQ(b.order_count(), 0u);
    EXPECT_FALSE(b.best_bid().has_value());
    EXPECT_FALSE(b.cancel(1));                   // second cancel fails
}

TEST(Cancel, UnknownIdReturnsFalse) {
    OrderBook b;
    EXPECT_FALSE(b.cancel(999));
}

TEST(Cancel, FilledOrderCannotBeCancelled) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    b.add_limit(2, B, 100, 5);                   // order 1 is fully filled and gone
    EXPECT_FALSE(b.cancel(1));
}

TEST(Cancel, EmptyLevelIsRemoved) {
    OrderBook b;
    b.add_limit(1, B, 100, 5);
    b.add_limit(2, B, 99, 5);
    EXPECT_TRUE(b.cancel(1));
    EXPECT_EQ(b.level_count(B), 1u);
    EXPECT_EQ(*b.best_bid(), 99);
}

TEST(Cancel, MiddleOrderKeepsFifoOfOthers) {
    OrderBook b;
    b.add_limit(1, S, 100, 1);
    b.add_limit(2, S, 100, 1);
    b.add_limit(3, S, 100, 1);
    EXPECT_TRUE(b.cancel(2));
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(1, S, 100, 1), R(3, S, 100, 1)}));
    EXPECT_EQ(b.qty_at(S, 100), 2);
}

TEST(Cancel, PartiallyFilledOrderCancelsRemainder) {
    OrderBook b;
    b.add_limit(1, S, 100, 10);
    b.add_limit(2, B, 100, 4);
    EXPECT_TRUE(b.cancel(1));
    EXPECT_EQ(b.order_count(), 0u);
}

// ---------- validation / ids ----------
TEST(Validation, DuplicateRestingIdRejectedAndBookUnchanged) {
    OrderBook b;
    b.add_limit(1, B, 100, 10);
    Result r = b.add_limit(1, S, 105, 3);
    EXPECT_EQ(r.status, Status::RejectedDuplicateId);
    EXPECT_TRUE(r.trades.empty());
    EXPECT_EQ(b.order_count(), 1u);
    EXPECT_FALSE(b.best_ask().has_value());
}

TEST(Validation, DuplicateIdAlsoRejectedForMarketAndIoc) {
    OrderBook b;
    b.add_limit(1, B, 100, 10);
    EXPECT_EQ(b.add_market(1, S, 5).status, Status::RejectedDuplicateId);
    EXPECT_EQ(b.add_ioc(1, S, 90, 5).status, Status::RejectedDuplicateId);
    EXPECT_EQ(b.qty_at(B, 100), 10);             // nothing traded
}

TEST(Validation, InvalidQtyOrPriceRejected) {
    OrderBook b;
    EXPECT_EQ(b.add_limit(1, B, 100, 0).status,  Status::RejectedInvalid);
    EXPECT_EQ(b.add_limit(2, B, 100, -5).status, Status::RejectedInvalid);
    EXPECT_EQ(b.add_limit(3, B, 0, 5).status,    Status::RejectedInvalid);
    EXPECT_EQ(b.add_limit(4, B, -1, 5).status,   Status::RejectedInvalid);
    EXPECT_EQ(b.add_market(5, B, 0).status,      Status::RejectedInvalid);
    EXPECT_EQ(b.add_ioc(6, B, 100, 0).status,    Status::RejectedInvalid);
    EXPECT_EQ(b.order_count(), 0u);
}

TEST(Validation, InvalidIsCheckedBeforeDuplicate) {
    OrderBook b;
    b.add_limit(1, B, 100, 10);
    EXPECT_EQ(b.add_limit(1, B, 100, 0).status, Status::RejectedInvalid);
}

TEST(Validation, IdCanBeReusedAfterFillOrCancel) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    b.add_limit(2, B, 100, 5);                   // id 1 filled
    EXPECT_EQ(b.add_limit(1, B, 90, 1).status, Status::Accepted);
    EXPECT_TRUE(b.cancel(1));
    EXPECT_EQ(b.add_limit(1, B, 91, 1).status, Status::Accepted);
}

// ---------- modify ----------
TEST(Modify, QtyDecreaseKeepsPriority) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    b.add_limit(2, S, 100, 5);
    EXPECT_EQ(b.modify(1, 100, 2).status, Status::Accepted);
    Result r = b.add_limit(3, B, 100, 3);
    EXPECT_EQ(r.trades, (Trades{T(3, 1, 100, 2), T(3, 2, 100, 1)}));
}

TEST(Modify, QtyIncreaseLosesPriority) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    b.add_limit(2, S, 100, 5);
    EXPECT_EQ(b.modify(1, 100, 8).status, Status::Accepted);
    Result r = b.add_limit(3, B, 100, 3);
    EXPECT_EQ(r.trades, (Trades{T(3, 2, 100, 3)}));      // order 2 is now first
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(2, S, 100, 2), R(1, S, 100, 8)}));
}

TEST(Modify, SameQtySamePriceIsNoOp) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    b.add_limit(2, S, 100, 5);
    EXPECT_EQ(b.modify(1, 100, 5).status, Status::Accepted);
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(1, S, 100, 5), R(2, S, 100, 5)}));
}

TEST(Modify, PriceChangeMovesLevelAndLosesPriority) {
    OrderBook b;
    b.add_limit(1, S, 100, 5);
    b.add_limit(2, S, 101, 5);
    b.add_limit(3, S, 101, 5);
    EXPECT_EQ(b.modify(1, 101, 5).status, Status::Accepted);
    EXPECT_EQ(*b.best_ask(), 101);
    EXPECT_EQ(b.level_count(S), 1u);
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{R(2, S, 101, 5), R(3, S, 101, 5), R(1, S, 101, 5)}));
}

TEST(Modify, PriceChangeThatCrossesTradesImmediately) {
    OrderBook b;
    b.add_limit(1, B, 99, 5);
    b.add_limit(2, S, 100, 5);
    Result r = b.modify(1, 100, 5);
    EXPECT_EQ(r.status, Status::Accepted);
    EXPECT_EQ(r.trades, (Trades{T(1, 2, 100, 5)}));
    EXPECT_EQ(b.order_count(), 0u);
}

TEST(Modify, UnknownIdAndInvalidArgs) {
    OrderBook b;
    EXPECT_EQ(b.modify(42, 100, 5).status, Status::RejectedUnknownId);
    b.add_limit(1, B, 100, 5);
    EXPECT_EQ(b.modify(1, 100, 0).status, Status::RejectedInvalid);
    EXPECT_EQ(b.modify(1, 0, 5).status,   Status::RejectedInvalid);
    EXPECT_EQ(b.qty_at(B, 100), 5);                      // unchanged
}

// ---------- snapshot ----------
TEST(Snapshot, BidsBestFirstThenAsksBestFirstFifoInside) {
    OrderBook b;
    b.add_limit(1, B, 99, 1);
    b.add_limit(2, B, 100, 2);
    b.add_limit(3, B, 100, 3);
    b.add_limit(4, S, 102, 4);
    b.add_limit(5, S, 101, 5);
    EXPECT_EQ(b.snapshot(), (std::vector<RestingOrder>{
        R(2, B, 100, 2), R(3, B, 100, 3), R(1, B, 99, 1),
        R(5, S, 101, 5), R(4, S, 102, 4)}));
}
