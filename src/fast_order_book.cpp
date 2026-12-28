#include "ob/fast_order_book.hpp"

using namespace std;

namespace ob {

// TODO(Week 1): replace every stub below with a real implementation.

FastOrderBook::FastOrderBook(Price max_price, std::size_t max_orders): max_price(max_price) {
    index.resize(max_orders+1);
};


std::optional<Price> FastOrderBook::best_bid() const { 
    if( bids.empty() )return nullopt;
    return bids.begin()->first;
}
std::optional<Price> FastOrderBook::best_ask() const { 
    if( asks.empty() )return nullopt;
    return asks.begin()->first;
}
Qty FastOrderBook::qty_at(Side side , Price price) const {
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
std::size_t FastOrderBook::order_count() const  { 
    return resting_count;
}
std::size_t FastOrderBook::level_count(Side side) const  { 
    if(side == Side::Buy)return bids.size();
    else return asks.size();
}
std::vector<RestingOrder> FastOrderBook::snapshot() const {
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

void FastOrderBook::rest(OrderId id, Side side, Price price, Qty qty){
    Level& lvl = (side == Side::Buy ? bids[price] : asks[price]);
    lvl.push_back( Order{id,side,price,qty} );
    index[id] = Loc{1 , side , price , prev(lvl.end())};
    resting_count++;
}

template <class OppBook>
void FastOrderBook::match(OrderId taker, Side side, bool has_limit, Price limit, Qty& remaining, OppBook& opp, std::vector<Trade>& trades){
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
                index[it->id].live = 0;
                resting_count--;
                auto temp = it;
                it++;
                lvl.erase(temp);
            }
            else it++;
        }
        if( lvl.empty() )opp.erase(p);
    }
}

Result FastOrderBook::submit(OrderId id , Side side , Price price , Qty qty , bool islimit , bool mayrest ){
    if(qty <= 0 || ( price <= 0 && islimit ))return {Status::RejectedInvalid, {}};
    if(id == 0 || id >= index.size())return {Status::RejectedInvalid, {}};
    if( index[id].live )return {Status::RejectedDuplicateId, {}};
    
    Result res;
    Qty rem = qty;
    
    if( side == Side::Buy )match(id,side,islimit,price,rem,asks,res.trades);
    else match(id,side,islimit,price,rem,bids,res.trades);
    
    if(mayrest && rem > 0)rest(id,side,price,rem);
    return res;
}

Result FastOrderBook::add_limit (OrderId id, Side side, Price price, Qty qty)  { 
    return submit(id,side,price,qty,1,1);
}
Result FastOrderBook::add_market(OrderId id, Side side, Qty qty){
    return submit(id,side,0,qty,0,0);
}
Result FastOrderBook::add_ioc(OrderId id, Side side, Price price, Qty qty){
    return submit(id,side,price,qty,1,0);
}
bool FastOrderBook::cancel(OrderId id){
    if( id == 0 || id >= index.size() || ! index[id].live  )return 0;
    Loc &loc = index[id];
    
    if( loc.side == Side::Buy ){
        bids[ loc.price ].erase( loc.it );
        if( bids[loc.price].empty() )bids.erase(loc.price);
    }
    else {
        asks[ loc.price ].erase(loc.it);
        if( asks[loc.price].empty() )asks.erase(loc.price);
    }
    
    index[id].live = 0;
    resting_count--;
    
    return 1;
}
Result FastOrderBook::modify(OrderId id, Price price , Qty qty){
    // return Result{Status::RejectedInvalid,{}};
    if( id == 0 || id >= index.size() || !index[id].live )return Result{Status::RejectedUnknownId,{}};
    if( price <= 0 || qty <= 0)return Result{Status::RejectedInvalid,{}};
    
    Loc loc = index[id];    
    Price oldp = loc.price;
    Qty oldq = loc.it->qty;

    if( oldp == price && qty <= oldq ){
        loc.it->qty = qty;
        return Result{Status::Accepted,{}};
    }

    cancel(id);
    return add_limit(id,loc.side,price,qty);
    
}    


bool FastOrderBook::check_invariants(){
    size_t count = 0;
    for(auto &[p,lvl] : bids){
        if(lvl.empty())return 0;
        for(auto &order : lvl){
            if( order.qty <= 0 || order.price != p || order.side != Side::Buy )return 0;
            if( order.id == 0 || order.id >= index.size() || !index[order.id].live )return 0;
            count++;
        }
    }
    for(auto &[p,lvl] : asks){
        if(lvl.empty())return 0;
        for(auto &order : lvl){
            if( order.qty <= 0 || order.price != p || order.side != Side::Sell )return 0;
            if( order.id == 0 || order.id >= index.size() || !index[order.id].live )return 0;
            count++;
        }
    }

    if( (!bids.empty() && !asks.empty() && best_bid() >= best_ask()) || count != resting_count )return 0;
    return 1;
}

}  // namespace ob
