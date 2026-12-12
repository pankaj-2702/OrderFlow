
#include "book/OrderBook.hpp"



namespace orderflow {

void OrderBook::addOrder(const Order& order) {
   
   if(order.canonicalSide==Side::BUY){
    // add to bids
    //std::pair<iterator, bool> result
    auto result = bids.try_emplace(order.canonicalPrice, PriceLevel{});
    //Imagine what is does->
   // result.first=whole entry in map
   // result.first->second=PriceLevel entry in map
   // result.first->second.orders=List inside PriceLevel 
    result.first->second.orders.push_back(order);

   }else if(order.canonicalSide==Side::SELL){
    //add to asks
    auto [it,inserted] = asks.try_emplace(order.canonicalPrice, PriceLevel{});
    it->second.orders.push_back(order);
   }
  
}






} // namespace orderflow
