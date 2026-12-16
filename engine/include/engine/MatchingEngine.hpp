#pragma once

#include "core/Command.hpp"
#include "book/OrderBook.hpp"

namespace orderflow {

class MatchingEngine {
public:
    void process(Command command);


private:
    OrderBook orderbook;
    void submitOrder(const SubmitOrder& command);
    void cancelOrder(const CancelOrder& command);
  };
} // namespace orderflow