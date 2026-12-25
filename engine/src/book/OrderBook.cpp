
#include "book/OrderBook.hpp"
#include "book/OrderBookSnapshot.hpp"

#include <stdexcept>


namespace orderflow {

  // ADD_ORDER function 
void OrderBook::addOrder(Order& order) {
   
   if(order.canonicalSide==Side::BUY){
    // add to bids
    //std::pair<iterator, bool> result
    auto result = bids.try_emplace(order.canonicalPrice, PriceLevel{});
    //Imagine what is does->
   // result.first=whole entry in map
   // result.first->second=PriceLevel entry in map
   // result.first->second.orders=List inside PriceLevel 
   //  result.first->second.orders.push_back(order);
   auto position = result.first->second.orders.insert(
     result.first->second.orders.end(), &order
     );
   //   list.insert(position, value);
   // insert instead of push_back because we need iterator.
   // insert return that and push_back don't
   //

   //push the orderHandle into unordered_map
   orderIndex[order.orderId]={
      Side::BUY,
      order.canonicalPrice,
      position
   };

   }else if(order.canonicalSide==Side::SELL){
    //add to asks
    auto [it,inserted] = asks.try_emplace(order.canonicalPrice, PriceLevel{});
   //  it->second.orders.push_back(order);

    auto position = it->second.orders.insert(
       it->second.orders.end(), &order
    );

    orderIndex[order.orderId]={
      Side::SELL,
      order.canonicalPrice,
      position
   };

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
   return *bids.begin()->second.orders.front();
}

//GET_BEST_ASK_ORDER

Order& OrderBook::getBestAskOrder(){
    if(asks.empty()){
      throw std::out_of_range("No ask orders available");
   }
   return *asks.begin()->second.orders.front();
}


//REMOVE_BEST_ASK_ORDER

void OrderBook::removeBestAskOrder(){
    if (asks.empty()) return;
   int price = asks.begin()->first;
     //remove it's entry from unordered_map first
    orderIndex.erase((*asks.begin()->second.orders.front()).orderId);
    
    asks.begin()->second.orders.pop_front();
   
    removeEmptyLevel(false,price);
}

//REMOVE_BEST_BID_ORDER

void OrderBook::removeBestBidOrder(){
    if (bids.empty()) return;
   int price = bids.begin()->first;
   
    orderIndex.erase(bids.begin()->second.orders.front()->orderId);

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


//CANCEL_ORDER USING ID

bool OrderBook::cancelOrder(uint64_t orderId){


   auto found = orderIndex.find(orderId);

   if (found == orderIndex.end()) {
      return false;
   }

   OrderHandle it = found->second; 

   

   if(it.side==Side::BUY){
      PriceLevel& level = bids[it.price];

      level.orders.erase(it.position);

      removeEmptyLevel(true, it.price);

   }else if(it.side==Side::SELL){

      PriceLevel& level = asks[it.price];

      level.orders.erase(it.position);

      removeEmptyLevel(false, it.price);
   }

   orderIndex.erase(orderId);
   return true;
}



//For Testing 

const Order& OrderBook::getBestBidOrder() const {
    if (bids.empty()) {
        throw std::out_of_range("No BUY orders");
    }

    return *bids.begin()->second.orders.front();
}

const Order& OrderBook::getBestAskOrder() const {
    if (asks.empty()) {
        throw std::out_of_range("No SELL orders");
    }

    return *asks.begin()->second.orders.front();
}

OrderBookSnapshot OrderBook::createSnapshot() const {
    OrderBookSnapshot snapshot;

    // Copy bids (highest price to lowest price)
    for (const auto& [price, level] : bids) {
        PriceLevelSnapshot levelSnapshot;
        levelSnapshot.price = price;

        for (const Order* order : level.orders) {
            levelSnapshot.orders.push_back(*order);
      
        }

        snapshot.bids.push_back(std::move(levelSnapshot));
    }

    // Copy asks (lowest price to highest price)
    for (const auto& [price, level] : asks) {
        PriceLevelSnapshot levelSnapshot;
        levelSnapshot.price = price;

        for (const Order* order : level.orders) {
            levelSnapshot.orders.push_back(*order);
        }

        snapshot.asks.push_back(std::move(levelSnapshot));
    }

    return snapshot;
}

} // namespace orderflow
