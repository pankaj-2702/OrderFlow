#pragma once

#include "core/Command.hpp"
#include "book/OrderBook.hpp"
#include "core/Trade.hpp"
#include "queue/CommandQueue.hpp"

#include <vector>
#include <unordered_map>
#include <thread>

namespace orderflow {

class MatchingEngine {
public:

     MatchingEngine();
    ~MatchingEngine();

    MatchingEngine(const MatchingEngine&) = delete;
    MatchingEngine& operator=(const MatchingEngine&) = delete;

    

    void process(Command command);
    
    const OrderBook& getOrderBook() const {
    return orderbook;
}

const std::vector<Trade>& getTrades() const {
    return trades;
}

 const Order* getOrderById(uint64_t orderId) const;

 void enqueue(Command command);

private:
    std::unordered_map<uint64_t,Order> orderRegistry;
    OrderBook orderbook;
    std::vector<Trade> trades;
    CommandQueue commandQueue;
    std::thread worker;

    void submitOrder(const SubmitOrder& command);
    void cancelOrder(const CancelOrder& command);
    void matchOrders(Order& order);
    void run();
   
  };
} // namespace orderflow