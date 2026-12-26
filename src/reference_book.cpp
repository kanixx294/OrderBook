#include "ob/reference_book.hpp"

namespace ob {

// TODO(Week 2, Day 4): implement the brute-force oracle. All stubs for now.
Result ReferenceBook::add_limit (OrderId, Side, Price, Qty) { return {Status::RejectedInvalid, {}}; }
Result ReferenceBook::add_market(OrderId, Side, Qty)        { return {Status::RejectedInvalid, {}}; }
Result ReferenceBook::add_ioc   (OrderId, Side, Price, Qty) { return {Status::RejectedInvalid, {}}; }
bool   ReferenceBook::cancel    (OrderId)                   { return false; }
Result ReferenceBook::modify    (OrderId, Price, Qty)       { return {Status::RejectedUnknownId, {}}; }
std::optional<Price> ReferenceBook::best_bid() const { return std::nullopt; }
std::optional<Price> ReferenceBook::best_ask() const { return std::nullopt; }
std::vector<RestingOrder> ReferenceBook::snapshot() const { return {}; }

}  // namespace ob
