#include "ob/reference_book.hpp"
#include <algorithm>

namespace ob {

int ReferenceBook::find(OrderId id) const {
    for (std::size_t i = 0; i < orders_.size(); ++i)
        if (orders_[i].id == id) return static_cast<int>(i);
    return -1;
}

Result ReferenceBook::submit(OrderId id, Side side, bool has_limit, Price price, Qty qty, bool may_rest) {
    Result res;
    if (qty <= 0 || (has_limit && price <= 0)) { res.status = Status::RejectedInvalid;     return res; }
    if (find(id) >= 0)                         { res.status = Status::RejectedDuplicateId; return res; }

    Qty remaining = qty;
    while (remaining > 0) {
        // find the best opposite-side order that this order is willing to trade with
        int best = -1;
        for (std::size_t i = 0; i < orders_.size(); ++i) {
            const E& o = orders_[i];
            if (o.side == side) continue;                              // same side: no trade
            if (has_limit) {
                bool crosses = (side == Side::Buy) ? (price >= o.price) : (price <= o.price);
                if (!crosses) continue;
            }
            if (best < 0) { best = static_cast<int>(i); continue; }
            const E& b = orders_[best];
            bool better = (side == Side::Buy)
                ? (o.price < b.price || (o.price == b.price && o.seq < b.seq))   // lower ask, then older
                : (o.price > b.price || (o.price == b.price && o.seq < b.seq));  // higher bid, then older
            if (better) best = static_cast<int>(i);
        }
        if (best < 0) break;                                           // nothing left to trade with

        E& m = orders_[best];
        Qty q = std::min(remaining, m.qty);
        res.trades.push_back(Trade{id, m.id, m.price, q});             // maker's price
        remaining -= q;
        m.qty -= q;
        if (m.qty == 0) orders_.erase(orders_.begin() + best);
    }
    if (remaining > 0 && may_rest) orders_.push_back(E{id, side, price, remaining, next_seq_++});
    return res;
}

Result ReferenceBook::add_limit (OrderId id, Side s, Price p, Qty q) { return submit(id, s, true,  p, q, true);  }
Result ReferenceBook::add_ioc   (OrderId id, Side s, Price p, Qty q) { return submit(id, s, true,  p, q, false); }
Result ReferenceBook::add_market(OrderId id, Side s, Qty q)          { return submit(id, s, false, 0, q, false); }

bool ReferenceBook::cancel(OrderId id) {
    int i = find(id);
    if (i < 0) return false;
    orders_.erase(orders_.begin() + i);
    return true;
}

Result ReferenceBook::modify(OrderId id, Price new_price, Qty new_qty) {
    int i = find(id);
    if (i < 0) return Result{Status::RejectedUnknownId, {}};
    if (new_price <= 0 || new_qty <= 0) return Result{Status::RejectedInvalid, {}};
    E& o = orders_[i];
    if (new_price == o.price && new_qty == o.qty) return Result{};                  // no-op
    if (new_price == o.price && new_qty < o.qty) { o.qty = new_qty; return Result{}; } // keeps priority
    Side side = o.side;                       // copy BEFORE erasing: o dangles after erase
    orders_.erase(orders_.begin() + i);
    return add_limit(id, side, new_price, new_qty);                                  // back of the queue
}

std::optional<Price> ReferenceBook::best_bid() const {
    std::optional<Price> r;
    for (const E& o : orders_) if (o.side == Side::Buy && (!r || o.price > *r)) r = o.price;
    return r;
}
std::optional<Price> ReferenceBook::best_ask() const {
    std::optional<Price> r;
    for (const E& o : orders_) if (o.side == Side::Sell && (!r || o.price < *r)) r = o.price;
    return r;
}

std::vector<RestingOrder> ReferenceBook::snapshot() const {
    std::vector<E> bids, asks;
    for (const E& o : orders_) (o.side == Side::Buy ? bids : asks).push_back(o);
    std::sort(bids.begin(), bids.end(), [](const E& x, const E& y) {
        return x.price != y.price ? x.price > y.price : x.seq < y.seq; });   // high price first, then FIFO
    std::sort(asks.begin(), asks.end(), [](const E& x, const E& y) {
        return x.price != y.price ? x.price < y.price : x.seq < y.seq; });   // low price first, then FIFO
    std::vector<RestingOrder> v;
    for (const E& o : bids) v.push_back({o.id, o.side, o.price, o.qty});
    for (const E& o : asks) v.push_back({o.id, o.side, o.price, o.qty});
    return v;
}

}  // namespace ob