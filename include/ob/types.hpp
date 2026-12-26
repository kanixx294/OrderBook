#pragma once
// Shared vocabulary types. You do NOT need to change this file.
#include <cstdint>
#include <ostream>
#include <vector>

namespace ob {

using OrderId = std::uint64_t;
using Price   = std::int64_t;   // integer "ticks" (e.g. 10025 = 100.25). Never use double for prices.
using Qty     = std::int64_t;

enum class Side { Buy, Sell };

enum class Status {
    Accepted,
    RejectedDuplicateId,   // an order with this id is currently resting in the book
    RejectedInvalid,       // qty <= 0, or price <= 0 (for orders that carry a price)
    RejectedUnknownId      // modify() of an id that is not resting
};

struct Trade {
    OrderId taker_id;  // the incoming order that caused the match
    OrderId maker_id;  // the resting order that was already in the book
    Price   price;     // ALWAYS the maker's (resting) price
    Qty     qty;
};

struct Result {
    Status             status = Status::Accepted;
    std::vector<Trade> trades;   // in the order they happened
};

// One resting order as seen from outside (used by snapshot()).
struct RestingOrder {
    OrderId id;
    Side    side;
    Price   price;
    Qty     qty;     // remaining quantity
};

inline bool operator==(const Trade& a, const Trade& b) {
    return a.taker_id == b.taker_id && a.maker_id == b.maker_id && a.price == b.price && a.qty == b.qty;
}
inline bool operator==(const RestingOrder& a, const RestingOrder& b) {
    return a.id == b.id && a.side == b.side && a.price == b.price && a.qty == b.qty;
}
inline std::ostream& operator<<(std::ostream& os, const Trade& t) {
    return os << "Trade{taker=" << t.taker_id << " maker=" << t.maker_id << " price=" << t.price << " qty=" << t.qty << "}";
}
inline std::ostream& operator<<(std::ostream& os, const RestingOrder& o) {
    return os << "Resting{id=" << o.id << (o.side == Side::Buy ? " BUY " : " SELL ") << o.price << " x" << o.qty << "}";
}

}  // namespace ob
