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

    levels[0].resize(max_price+1);
    levels[1].resize(max_price+1);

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

void FastOrderBook::fix_best(Side side , Price price){
    size_t s = ( side == Side::Buy ? 0 : 1 );
    if( best[s] != price )return;

    if( s == 0 ){
        Price q = price - 1;
        while( q >= 1 && levels[0][q].head == nil )q--;
        best[0] = (q >= 1 ? q : -1);
    }
    else{
        Price q = price + 1;
        while( q <= max_price && levels[1][q].head == nil )q++;
        best[1] = (q <= max_price ? q : -1);
    }

}


std::optional<Price> FastOrderBook::best_bid() const { 
    if( best[0] == -1 )return nullopt;
    return best[0];
}
std::optional<Price> FastOrderBook::best_ask() const { 
    if( best[1] == -1)return nullopt;
    return best[1];
}
Qty FastOrderBook::qty_at(Side side , Price price) const {
    if( price > max_price || price < 1  )return 0;     

    if( side == Side::Buy ){
        return levels[0][price].qty;
    }
    else{
        return levels[1][price].qty;
    }
}
std::size_t FastOrderBook::order_count() const  { 
    return resting_count;
}
std::size_t FastOrderBook::level_count(Side side) const  { 
    if(side == Side::Buy)return level_counts[0];
    else return level_counts[1];
}
std::vector<RestingOrder> FastOrderBook::snapshot() const {
    vector<RestingOrder> res;
    auto it = best[0];
    while(it != -1 && it >= 1 ){
        auto curr = levels[0][it].head;
        while(curr != nil){
            res.push_back( RestingOrder{ pool[curr].id , pool[curr].side , pool[curr].price , pool[curr].qty } );
            curr = pool[curr].next;
        }
        it--;
    }
    auto git = best[1];
    while(git != -1 && git <= max_price){
        auto curr = levels[1][git].head;
        while(curr != nil){
            res.push_back( RestingOrder{ pool[curr].id , pool[curr].side , pool[curr].price , pool[curr].qty } );
            curr = pool[curr].next;
        }
        git++;
    }
    return res;
}

void FastOrderBook::rest(OrderId id, Side side, Price price, Qty qty){
    size_t s = (side == Side::Buy ? 0 : 1);
    Level& lvl = levels[s][price];
    if (lvl.head == nil) {
        ++level_counts[s];
        if (s == 0){
            if (best[0] == -1 || price > best[0]) best[0] = price;
        }
        else{
            if (best[1] == -1 || price < best[1]) best[1] = price;
        }
    }

    uint32_t ind = alloc_node();
    pool[ind].id = id;
    pool[ind].side = side;
    pool[ind].qty = qty;
    pool[ind].price = price;

    link_back( lvl , ind );
    index[id] = ind;

    resting_count++;
}


void FastOrderBook::match(OrderId taker, Side side, bool has_limit, Price limit, Qty& remaining, std::vector<Trade>& trades){
    int opp = (side == Side::Buy ? 1 : 0);
    while(1){
        if(best[opp] == -1 || remaining == 0)break;
        Price p = best[opp];
        
        bool stop = ( side == Side::Buy ? limit < p : limit > p );
        if(has_limit && stop)break;
        
        Level& lvl = levels[opp][best[opp]];
        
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
        if( lvl.head == nil ){
            if(opp)fix_best(Side::Sell , p);
            else fix_best(Side::Buy , p);
            level_counts[opp]--;
        }
    }
}

Result FastOrderBook::submit(OrderId id , Side side , Price price , Qty qty , bool islimit , bool mayrest ){
    if(qty <= 0 || ( (price <= 0 || price > max_price) && islimit ))return {Status::RejectedInvalid, {}};
    if(id == 0 || id >= index.size())return {Status::RejectedInvalid, {}};
    if( index[id] != nil )return {Status::RejectedDuplicateId, {}};
    if (mayrest && free_head == nil) return {Status::RejectedInvalid, {}};

    Result res;
    Qty rem = qty;
    
    if( side == Side::Buy )match(id,side,islimit,price,rem,res.trades);
    else match(id,side,islimit,price,rem,res.trades);
    
    if(mayrest && rem > 0 ){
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
        Level &lvl = levels[0][node.price];
        unlink( lvl , index[id] );
        free_node(index[id]);
     
        if(lvl.head == nil){
            fix_best(Side::Buy , node.price);
            level_counts[0]--;
        }
        
    }
    else {
        Level &lvl = levels[1][node.price];
        unlink( lvl , index[id] );
        free_node(index[id]);
     
        if(lvl.head == nil){
            fix_best(Side::Sell , node.price);
            level_counts[1]--;
        }   
    }
    
    index[id] = nil;
    resting_count--;
    
    return 1;
}
Result FastOrderBook::modify(OrderId id, Price price , Qty qty){
    // return Result{Status::RejectedInvalid,{}};
    if( id == 0 || id >= index.size() || index[id] == nil )return Result{Status::RejectedUnknownId,{}};
    if( price <= 0 || price > max_price || qty <= 0)return Result{Status::RejectedInvalid,{}};
    
    Node node = pool[index[id]];    
    Price oldp = node.price;
    Qty oldq = node.qty;

    if( oldp == price && qty <= oldq ){
        uint32_t n = index[id];
        size_t s = (node.side == Side::Buy ? 0 : 1);
        levels[s][oldp].qty -= (oldq - qty); 
        pool[n].qty = qty;
        return Result{Status::Accepted,{}};
    }

    cancel(id);
    return add_limit(id,node.side,price,qty);
    
}    


bool FastOrderBook::check_invariants() const{
    size_t total_orders = 0;

    for (int s = 0; s < 2; ++s) {
        Side expected_side = (s == 0) ? Side::Buy : Side::Sell;
        Price true_best = -1;
        size_t true_levels = 0;

        for (Price p = 1; p <= max_price; ++p) {
            const Level& lvl = levels[s][p];

            if (lvl.head == nil) {
                if (lvl.tail != nil || lvl.qty != 0) return false;
                continue;
            }

            ++true_levels;
            if (s == 0) {
                if (true_best == -1 || p > true_best) true_best = p;
            } else {
                if (true_best == -1 || p < true_best) true_best = p;
            }

            Qty lvl_sum = 0;
            uint32_t prev = nil;
            uint32_t curr = lvl.head;

            while (curr != nil) {
                const Node& order = pool[curr];
                if (order.prev != prev) return false;
                if (order.qty <= 0 || order.price != p || order.side != expected_side) return false;
                if (order.id == 0 || order.id >= index.size() || index[order.id] != curr) return false;

                lvl_sum += order.qty;
                ++total_orders;
                prev = curr;
                curr = order.next;
            }

            if (prev != lvl.tail) return false;
            if (lvl_sum != lvl.qty) return false;
        }

        if (true_best != best[s]) return false;
        if (true_levels != level_counts[s]) return false;
    }

    if (best[0] != -1 && best[1] != -1 && best[0] >= best[1]) return false;
    if (total_orders != resting_count) return false;

    return true;
}

}  // namespace ob
