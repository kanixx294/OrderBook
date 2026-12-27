#pragma once
// Week 2, Day 4: the SLOW-BUT-OBVIOUSLY-CORRECT oracle.
// It must have exactly the same public API and exactly the same rules as OrderBook
// (see the rules comment in order_book.hpp), but it is deliberately dumb:
// keep ONE std::vector of resting orders (each with a growing sequence number), and for every
// operation just scan the whole vector. No maps, no lists, no cleverness. Speed is irrelevant.
#include <optional>
#include <vector>
#include "ob/types.hpp"

namespace ob {

class ReferenceBook {
public:
    Result add_limit (OrderId id, Side side, Price price, Qty qty);
    Result add_market(OrderId id, Side side, Qty qty);
    Result add_ioc   (OrderId id, Side side, Price price, Qty qty);
    bool   cancel    (OrderId id);
    Result modify    (OrderId id, Price new_price, Qty new_qty);
    std::optional<Price> best_bid() const;
    std::optional<Price> best_ask() const;
    std::vector<RestingOrder> snapshot() const;   // same ordering rules as OrderBook::snapshot()

private:
    struct E { OrderId id; Side side; Price price; Qty qty; std::uint64_t seq; };
    std::vector<E> orders_;            // every resting order, in no particular order
    std::uint64_t  next_seq_ = 0;      // arrival counter: smaller seq = arrived earlier

    int    find(OrderId id) const;     // index in orders_, or -1
    Result submit(OrderId id, Side side, bool has_limit, Price price, Qty qty, bool may_rest);

};

}  // namespace ob
