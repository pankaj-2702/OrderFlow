
#include "book/OrderBook.hpp"
#include <stdexcept>


namespace orderflow {

  // ADD_ORDER function 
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

//GET_BEST_BID

std::optional<int> OrderBook::getBestBid() const {
   
   if(bids.empty()) return std::nullopt;

   auto price_level = bids.begin();
   int price = price_level->first;
   return price;
}

//GET_BEST_ASK

std::optional<int> OrderBook::getBestAsk() const {
   
   if(asks.empty()) return std::nullopt;

   auto price_level = asks.begin();
   int price = price_level->first;
   return price;
}

//GET_BEST_BID_ORDER

Order& OrderBook::getBestBidOrder(){
   if(bids.empty()){
      throw std::out_of_range("No bid orders available");
   }
   return bids.begin()->second.orders.front();
}

//GET_BEST_ASK_ORDER

Order& OrderBook::getBestAskOrder(){
    if(asks.empty()){
      throw std::out_of_range("No ask orders available");
   }
   return asks.begin()->second.orders.front();
}


//REMOVE_BEST_ASK_ORDER

void OrderBook::removeBestAskOrder(){
    if (asks.empty()) return;
   int price = asks.begin()->first;

    asks.begin()->second.orders.pop_front();

    removeEmptyLevel(false,price);
}

//REMOVE_BEST_BID_ORDER

void OrderBook::removeBestBidOrder(){
    if (bids.empty()) return;
   int price = bids.begin()->first;

    bids.begin()->second.orders.pop_front();

    removeEmptyLevel(true,price);
}

//Delete EMPTY LEVEL

void OrderBook::removeEmptyLevel(bool isBuy,int price){
   if(isBuy){
      auto it = bids.find(price);

        if (it != bids.end() && it->second.orders.empty()) {
            bids.erase(it);
        }
   }else{
     auto it = asks.find(price);

        if (it != asks.end() && it->second.orders.empty()) {
            asks.erase(it);
        }
   }
}

} // namespace orderflow
