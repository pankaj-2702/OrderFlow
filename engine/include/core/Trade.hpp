#pragma once
#include <cstdint>

namespace orderflow {

struct Trade {
    uint64_t buyOrderId;
    uint64_t sellOrderId;

    int executionPrice;
    int quantity;
};

}