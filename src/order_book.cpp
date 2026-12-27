#include "ob/order_book.hpp"

using namespace std;

namespace ob {

// TODO(Week 1): replace every stub below with a real implementation.

Result OrderBook::add_market(OrderId, Side, Qty)         { return {Status::RejectedInvalid, {}}; }
Result OrderBook::add_ioc   (OrderId, Side, Price, Qty)  { return {Status::RejectedInvalid, {}}; }
bool   OrderBook::cancel    (OrderId)                    { return false; }
Result OrderBook::modify    (OrderId, Price, Qty)        { return {Status::RejectedUnknownId, {}}; }

std::optional<Price> OrderBook::best_bid() const { 
    if( bids.empty() )return nullopt;
    return bids.begin()->first;
}
std::optional<Price> OrderBook::best_ask() const { 
    if( asks.empty() )return nullopt;
    return asks.begin()->first;
}
Qty OrderBook::qty_at(Side side , Price price) const {
    Qty q = 0;
    if( side == Side::Buy ){
        auto key = bids.find(price);
        if( key == bids.end() )return q;

        auto iter = (key->second).begin();
        auto ender = (key->second).end();

        while(iter != ender){
            q += (*iter).qty;
            iter++;
        }
        return q;
    }
    else{
        auto key = asks.find(price);
        if( key == asks.end() )return q;

        auto iter = (key->second).begin();
        auto ender = (key->second).end();

        while(iter != ender){
            q += (*iter).qty;
            iter++;
        }
        return q;

    }
}
std::size_t OrderBook::order_count() const  { 
    return index.size();
}
std::size_t OrderBook::level_count(Side side) const  { 
    if(side == Side::Buy)return bids.size();
    else return asks.size();
}
std::vector<RestingOrder> OrderBook::snapshot() const {
    vector<RestingOrder> res;
    auto it = bids.begin();
    while(it != bids.end()){
        auto curr = it->second.begin();
        while(curr != it->second.end()){
            res.push_back( RestingOrder{ curr->id , curr->side , curr->price , curr->qty } );
            curr++;
        }
        it++;
    }
    auto git = asks.begin();
    while(git != asks.end()){
        auto curr = git->second.begin();
        while(curr != git->second.end()){
            res.push_back( RestingOrder{ curr->id , curr->side , curr->price , curr->qty } );
            curr++;
        }
        git++;
    }
    return res;
}

void OrderBook::rest(OrderId id, Side side, Price price, Qty qty){
    Level& lvl = (side == Side::Buy ? bids[price] : asks[price]);
    lvl.push_back( Order{id,side,price,qty} );
    index[id] = Loc{side , price , prev(lvl.end())};
}

template <class OppBook>
void OrderBook::match(OrderId taker, Side side, bool has_limit, Price limit, Qty& remaining, OppBook& opp, std::vector<Trade>& trades){
    while(1){
        if(opp.empty() || remaining == 0)break;
        Price p = opp.begin()->first;

        bool stop = ( side == Side::Buy ? limit < p : limit > p );
        if(has_limit && stop)break;

        Level& lvl = opp.begin()->second;

        auto it = lvl.begin();
        while(it != lvl.end() && remaining > 0){
            Qty& q = it->qty;
            Qty traded = min( remaining , q );
            trades.push_back( Trade{ taker , it->id , p , traded } );
            remaining -= traded;
            q -= traded;
            if( q == 0 ){
                index.erase(it->id);
                auto temp = it;
                it++;
                lvl.erase(temp);
            }
            else it++;
        }
        if( lvl.empty() )opp.erase(p);
    }
}

Result OrderBook::add_limit (OrderId id, Side side, Price price, Qty qty)  { 
    Result res;
    Qty rem = qty;
    if( side == Side::Buy )match(id,side,1,price,rem,asks,res.trades);
    else match(id,side,1,price,rem,bids,res.trades);

    if(rem > 0)rest(id,side,price,rem);
    return res;
}

}  // namespace ob
