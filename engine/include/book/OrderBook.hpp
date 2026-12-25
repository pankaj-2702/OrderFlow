
#pragma once

#include "core/Order.hpp"
#include "book/OrderBookSnapshot.hpp"

#include <map>
#include <unordered_map>
#include <list>
#include <functional>
#include <optional>

namespace orderflow {

struct PriceLevel {
    std::list<Order*> orders;
};

struct OrderHandle {
    Side side;
    int price;
    std::list<Order*>::iterator position;
};

class OrderBook {
private:
    std::map<int,PriceLevel> asks;
    std::map<int,PriceLevel , std::greater<int>> bids;
    std::unordered_map<uint64_t, OrderHandle> orderIndex;
   
public:

   void addOrder(Order& order);
   std::optional<int> getBestBid() const;
   std::optional<int> getBestAsk() const;
   Order& getBestBidOrder();
   Order& getBestAskOrder();

   void removeBestBidOrder();
   void removeBestAskOrder();

   //For testing 
   const Order& getBestBidOrder() const;
   const Order& getBestAskOrder() const;

   void removeEmptyLevel(bool isBuy, int price);
   bool cancelOrder(uint64_t orderId);

   OrderBookSnapshot createSnapshot() const;

};

} // namespace orderflow
