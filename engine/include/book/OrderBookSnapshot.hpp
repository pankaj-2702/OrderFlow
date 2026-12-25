
#pragma once

#include "core/Order.hpp"

#include <map>
#include <unordered_map>
#include <list>
#include <functional>


namespace orderflow {

struct PriceLevelSnapshot {
    int price;
    std::list<Order> orders;
};

struct OrderBookSnapshot{

    std::vector<PriceLevelSnapshot> asks;
    std::vector<PriceLevelSnapshot> bids;

 };
} // namespace orderflow
