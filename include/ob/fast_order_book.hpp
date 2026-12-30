#pragma once
#include <cstddef>
#include <optional>
#include <vector>
#include "ob/types.hpp"
#include <bits/stdc++.h>

using namespace std;

namespace ob {

// ---------------------------------------------------------------------------
// FastOrderBook: ONE instrument. Single-threaded.
//
// THE RULES (the tests check exactly these):
//  1. Price priority: a buy matches the LOWEST ask first; a sell matches the HIGHEST bid first.
//  2. Time priority:  at the same price, the order that arrived first matches first (FIFO).
//  3. Trade price = the RESTING (maker) order's price, never the incoming order's price.
//  4. A buy limit order at price P crosses an ask at price A when P >= A.
//     A sell limit order at price P crosses a bid at price B when P <= B.
//  5. limit : match as much as possible, then REST the remainder in the book.
//     ioc   : like limit but the remainder is DISCARDED (never rests).
//     market: no price, matches everything available until filled; remainder DISCARDED.
//  6. Validation order for add_*: invalid (qty<=0, or price<=0 where a price exists) is
//     checked first, then duplicate id. A rejected call changes nothing and has no trades.
//  7. An id is a duplicate only while that order is RESTING. After it fills/cancels, the
//     id may be used again.
//  8. modify(id, new_price, new_qty):
//       - unknown id (not resting)           -> RejectedUnknownId (checked first)
//       - new_price <= 0 or new_qty <= 0     -> RejectedInvalid, nothing changes
//       - same price AND new_qty == old qty  -> Accepted, nothing changes
//       - same price AND new_qty <  old qty  -> reduce in place, KEEPS time priority
//       - otherwise (price changed, or qty increased) -> the order is removed and
//         re-submitted as a new limit order with the same id and side: it goes to the
//         BACK of its price level and may match immediately (trades returned).
//  9. cancel(id): true if the id was resting (now removed), false otherwise.
// ---------------------------------------------------------------------------
class FastOrderBook {
public:

    FastOrderBook(Price max_price, std::size_t max_orders);

    Result add_limit (OrderId id, Side side, Price price, Qty qty);
    Result add_market(OrderId id, Side side, Qty qty);
    Result add_ioc   (OrderId id, Side side, Price price, Qty qty);
    bool   cancel    (OrderId id);
    Result modify    (OrderId id, Price new_price, Qty new_qty);

    bool check_invariants() const;
    
    std::optional<Price> best_bid() const;           // highest resting buy price
    std::optional<Price> best_ask() const;           // lowest resting sell price
    Qty         qty_at(Side side, Price price) const; // total resting qty at that price, 0 if none
    std::size_t order_count() const;                  // number of resting orders
    std::size_t level_count(Side side) const;         // number of non-empty price levels on that side
    
    // All resting orders: bids from best (highest) price to worst, then asks from best
    // (lowest) to worst. Inside one price level: oldest first (FIFO order).
    std::vector<RestingOrder> snapshot() const;
    
    private:
    // TODO(Week 1, Day 3-4): your data structures go here.
    
    Price max_price;
    size_t resting_count = 0;

    static constexpr uint32_t nil = 0xFFFFFFFFu;

    struct Node{
        OrderId id;
        Side side;
        Qty qty;
        Price price;
        uint32_t prev;
        uint32_t next;
    };

    struct Level{
        uint32_t head = nil;
        uint32_t tail = nil;
        Qty qty = 0;
    };

    
    vector<uint32_t> index;

    // 0 - bids , 1 - asks
    vector<Level> levels[2];  
    Price best[2] = {-1,-1};
    size_t level_counts[2] = {0,0};

    vector<Node> pool;
    uint32_t free_head = nil;

    uint32_t alloc_node();
    void free_node(uint32_t n);
    void link_back(Level& lvl, uint32_t n);
    void unlink(Level& lvl, uint32_t n);

    void fix_best(Side side , Price price);

    void rest(OrderId id, Side side, Price price, Qty qty);

    void match(OrderId taker, Side side, bool has_limit, Price limit, Qty& remaining, std::vector<Trade>& trades);

    Result submit(OrderId id , Side side , Price price , Qty qty , bool islimit , bool mayrest );
    

};

}  // namespace ob
