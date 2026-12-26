// Command-file runner: reads commands from stdin (or a file via redirect), prints results.
//   LIMIT  <id> <B|S> <price> <qty>
//   IOC    <id> <B|S> <price> <qty>
//   MARKET <id> <B|S> <qty>
//   CANCEL <id>
//   MODIFY <id> <price> <qty>
//   BOOK                      (prints aggregated depth)
// Lines starting with '#' and blank lines are ignored.
// Try:   ./runner < examples/session1.txt
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include "ob/order_book.hpp"

using namespace ob;

static const char* status_name(Status s) {
    switch (s) {
        case Status::Accepted:            return "ACCEPTED";
        case Status::RejectedDuplicateId: return "REJECTED_DUPLICATE_ID";
        case Status::RejectedInvalid:     return "REJECTED_INVALID";
        case Status::RejectedUnknownId:   return "REJECTED_UNKNOWN_ID";
    }
    return "?";
}

static void print_result(const Result& r) {
    std::cout << status_name(r.status) << "\n";
    for (const Trade& t : r.trades)
        std::cout << "  TRADE taker=" << t.taker_id << " maker=" << t.maker_id
                  << " price=" << t.price << " qty=" << t.qty << "\n";
}

static void print_book(const OrderBook& book) {
    std::map<Price, Qty> bids, asks;
    for (const RestingOrder& o : book.snapshot())
        (o.side == Side::Buy ? bids : asks)[o.price] += o.qty;
    std::cout << "  ---- ASKS (high to low) ----\n";
    for (auto it = asks.rbegin(); it != asks.rend(); ++it) std::cout << "  " << it->first << "  x" << it->second << "\n";
    std::cout << "  ---- BIDS (high to low) ----\n";
    for (auto it = bids.rbegin(); it != bids.rend(); ++it) std::cout << "  " << it->first << "  x" << it->second << "\n";
}

int main() {
    OrderBook book;
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream in(line);
        std::string cmd; in >> cmd;
        OrderId id; std::string sd; Price price; Qty qty;
        std::cout << "> " << line << "\n";
        if (cmd == "LIMIT" || cmd == "IOC") {
            in >> id >> sd >> price >> qty;
            Side s = (sd == "B") ? Side::Buy : Side::Sell;
            print_result(cmd == "LIMIT" ? book.add_limit(id, s, price, qty) : book.add_ioc(id, s, price, qty));
        } else if (cmd == "MARKET") {
            in >> id >> sd >> qty;
            print_result(book.add_market(id, sd == "B" ? Side::Buy : Side::Sell, qty));
        } else if (cmd == "CANCEL") {
            in >> id;
            std::cout << (book.cancel(id) ? "CANCELLED" : "CANCEL_FAILED") << "\n";
        } else if (cmd == "MODIFY") {
            in >> id >> price >> qty;
            print_result(book.modify(id, price, qty));
        } else if (cmd == "BOOK") {
            print_book(book);
        } else {
            std::cout << "UNKNOWN_COMMAND\n";
        }
    }
}
