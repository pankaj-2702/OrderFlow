#pragma once

#include "core/Command.hpp"
#include "book/OrderBook.hpp"
#include "core/Trade.hpp"

#include <vector>
namespace orderflow {

class MatchingEngine {
public:
    void process(Command command);
    
    const OrderBook& getOrderBook() const {
    return orderbook;
}

const std::vector<Trade>& getTrades() const {
    return trades;
}

private:
    OrderBook orderbook;
    std::vector<Trade> trades;

    void submitOrder(const SubmitOrder& command);
    void cancelOrder(const CancelOrder& command);
    void matchOrders(Order& order);
  };
} // namespace orderflow