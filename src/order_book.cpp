#include "ob/order_book.hpp"

namespace ob {

// TODO(Week 1): replace every stub below with a real implementation.
Result OrderBook::add_limit (OrderId, Side, Price, Qty)  { return {Status::RejectedInvalid, {}}; }
Result OrderBook::add_market(OrderId, Side, Qty)         { return {Status::RejectedInvalid, {}}; }
Result OrderBook::add_ioc   (OrderId, Side, Price, Qty)  { return {Status::RejectedInvalid, {}}; }
bool   OrderBook::cancel    (OrderId)                    { return false; }
Result OrderBook::modify    (OrderId, Price, Qty)        { return {Status::RejectedUnknownId, {}}; }

std::optional<Price> OrderBook::best_bid() const { return std::nullopt; }
std::optional<Price> OrderBook::best_ask() const { return std::nullopt; }
Qty         OrderBook::qty_at(Side, Price) const { return 0; }
std::size_t OrderBook::order_count() const       { return 0; }
std::size_t OrderBook::level_count(Side) const   { return 0; }
std::vector<RestingOrder> OrderBook::snapshot() const { return {}; }

}  // namespace ob
