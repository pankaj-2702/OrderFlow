
#pragma once

#include "core/Order.hpp"

#include <map>
#include <list>
#include <functional>
#include <optional>

namespace orderflow {

struct PriceLevel {
    std::list<Order> orders;
};

class OrderBook {
private:
    std::map<int,PriceLevel> asks;
    std::map<int,PriceLevel , std::greater<int>> bids;
   
public:

   void addOrder(const Order& order);
   std::optional<int> getBestBid() const;
   std::optional<int> getBestAsk() const;
   Order& getBestBidOrder();
   Order& getBestAskOrder();

   void removeBestBidOrder();
   void removeBestAskOrder();
   void removeEmptyLevel(bool isBuy, int price);

};

} // namespace orderflow
