
#pragma once

#include "core/Order.hpp"

#include <map>
#include <list>
#include <functional>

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
   int getBestbid() const;
   int getBestask() const;
   Order& getBestBidOrder();
   Order& getBestAskOrder();
   void removeEmptyLevel(bool isBuy, int price);

};

} // namespace orderflow
