#include "ob/fast_order_book.hpp"

using namespace std;

namespace ob {

// TODO(Week 1): replace every stub below with a real implementation.

FastOrderBook::FastOrderBook(Price max_price, std::size_t max_orders): max_price(max_price) {
    index.resize(max_orders+1 , nil);
    pool.resize(max_orders);
    for(size_t i = 0 ; i < max_orders ; i++){
        pool[i].next = (i + 1 < max_orders) ? i + 1 : nil;
    }
    free_head = pool.empty() ? nil : 0;
};

uint32_t FastOrderBook::alloc_node(){
    uint32_t n = free_head;
    free_head = pool[free_head].next;
    return n;
}

void FastOrderBook::free_node(uint32_t n){
    pool[n].next = free_head;
    free_head = n;
}

void FastOrderBook::link_back(Level& lvl, uint32_t n){
    pool[n].next = nil;
    pool[n].prev = lvl.tail;

    
    if( lvl.head == nil )lvl.head = n;
    else pool[lvl.tail].next = n;
    
    lvl.tail = n;
    lvl.qty += pool[n].qty;
}

void FastOrderBook::unlink(Level& lvl, uint32_t n){
    if( pool[n].next != nil )pool[ pool[n].next ].prev = pool[n].prev;
    else lvl.tail = pool[n].prev;

    if( pool[n].prev != nil )pool[ pool[n].prev ].next = pool[n].next;
    else lvl.head = pool[n].next;
    
    lvl.qty -= pool[n].qty;
}


std::optional<Price> FastOrderBook::best_bid() const { 
    if( bids.empty() )return nullopt;
    return bids.begin()->first;
}
std::optional<Price> FastOrderBook::best_ask() const { 
    if( asks.empty() )return nullopt;
    return asks.begin()->first;
}
Qty FastOrderBook::qty_at(Side side , Price price) const {

    if( side == Side::Buy ){
        auto key = bids.find(price);
        if( key == bids.end() )return 0;        
        return (key->second).qty;
    }
    else{
        auto key = asks.find(price);
        if( key == asks.end() )return 0;
        return (key->second).qty;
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
        auto curr = it->second.head;
        while(1){
            res.push_back( RestingOrder{ pool[curr].id , pool[curr].side , pool[curr].price , pool[curr].qty } );
            if( curr == it->second.tail )break;
            curr = pool[curr].next;
        }
        it++;
    }
    auto git = asks.begin();
    while(git != asks.end()){
        auto curr = git->second.head;
        while(1){
            res.push_back( RestingOrder{ pool[curr].id , pool[curr].side , pool[curr].price , pool[curr].qty } );
            if( curr == git->second.tail )break;
            curr = pool[curr].next;
        }
        git++;
    }
    return res;
}

void FastOrderBook::rest(OrderId id, Side side, Price price, Qty qty){
    Level& lvl = (side == Side::Buy ? bids[price] : asks[price]);
    uint32_t ind = alloc_node();
    pool[ind].id = id;
    pool[ind].side = side;
    pool[ind].qty = qty;
    pool[ind].price = price;

    link_back( lvl , ind );
    index[id] = ind;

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
        
        auto it = lvl.head;
        while(it != nil && remaining > 0){
            Qty& q = pool[it].qty;
            Qty traded = min( remaining , q );
            trades.push_back( Trade{ taker , pool[it].id , p , traded } );
            remaining -= traded;
            q -= traded;
            lvl.qty -= traded;
            if( q == 0 ){
                auto temp = it;
                it = pool[it].next;

                index[pool[temp].id] = nil;

                unlink(lvl , temp);
                free_node(temp);

                resting_count--;
            }
            else it = pool[it].next;
        }
        if( lvl.head == nil )opp.erase(p);
    }
}

Result FastOrderBook::submit(OrderId id , Side side , Price price , Qty qty , bool islimit , bool mayrest ){
    if(qty <= 0 || ( price <= 0 && islimit ))return {Status::RejectedInvalid, {}};
    if(id == 0 || id >= index.size())return {Status::RejectedInvalid, {}};
    if( index[id] != nil )return {Status::RejectedDuplicateId, {}};
    
    Result res;
    Qty rem = qty;
    
    if( side == Side::Buy )match(id,side,islimit,price,rem,asks,res.trades);
    else match(id,side,islimit,price,rem,bids,res.trades);
    
    if(mayrest && rem > 0 ){
        if (free_head == nil) {
            res.status = Status::RejectedInvalid;
            return res;
        }
        rest(id, side, price, rem);
    }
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
    if( id == 0 || id >= index.size() || index[id] == nil  )return 0;

    Node &node = pool[index[id]];
    
    if( node.side == Side::Buy ){
        Level &lvl = bids[node.price];
        unlink( lvl , index[id] );
        free_node(index[id]);
     
        if(lvl.head == nil)bids.erase(node.price);   
    }
    else {
        Level &lvl = asks[node.price];
        unlink( lvl , index[id] );
        free_node(index[id]);
     
        if(lvl.head == nil)asks.erase(node.price);   
    }
    
    index[id] = nil;
    resting_count--;
    
    return 1;
}
Result FastOrderBook::modify(OrderId id, Price price , Qty qty){
    // return Result{Status::RejectedInvalid,{}};
    if( id == 0 || id >= index.size() || index[id] == nil )return Result{Status::RejectedUnknownId,{}};
    if( price <= 0 || qty <= 0)return Result{Status::RejectedInvalid,{}};
    
    Node node = pool[index[id]];    
    Price oldp = node.price;
    Qty oldq = node.qty;

    if( oldp == price && qty <= oldq ){
        pool[index[id]].qty = qty;
        return Result{Status::Accepted,{}};
    }

    cancel(id);
    return add_limit(id,node.side,price,qty);
    
}    


bool FastOrderBook::check_invariants(){
    size_t count = 0;
    for(auto &[p,lvl] : bids){
        if(lvl.head == nil)return 0;
        auto curr = lvl.head;
        while( curr != nil ){
            auto &order = pool[curr];
            if( order.qty <= 0 || order.price != p || order.side != Side::Buy )return 0;
            if( order.id == 0 || order.id >= index.size() || index[order.id] == nil )return 0;
            count++;
            curr = order.next;
        }

    }
    for(auto &[p,lvl] : asks){
        if(lvl.head == nil)return 0;
        auto curr = lvl.head;
        while( curr != nil ){
            auto &order = pool[curr];
            if( order.qty <= 0 || order.price != p || order.side != Side::Buy )return 0;
            if( order.id == 0 || order.id >= index.size() || index[order.id] == nil )return 0;
            count++;
            curr = order.next;
        }
    }

    if( (!bids.empty() && !asks.empty() && best_bid() >= best_ask()) || count != resting_count )return 0;
    return 1;
}

}  // namespace ob
