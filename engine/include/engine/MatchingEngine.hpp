#pragma once

#include "core/Command.hpp"

namespace orderflow {

class MatchingEngine {
public:
    void process(Command command);


private:
    void submitOrder(const SubmitOrder& command);
    void cancelOrder(const CancelOrder& command);
  };
} // namespace orderflow