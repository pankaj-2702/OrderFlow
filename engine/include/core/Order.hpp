
#pragma once

#include <cstdint>

namespace orderflow {

enum class Outcome {
    YES,
    NO
};

enum class OrderStatus {
    OPEN,
    PARTIALLY_FILLED,
    FILLED,
    CANCELLED
};

struct Order {
    uint64_t orderId;
    uint64_t userId;
    uint64_t marketId;

    Outcome outcome;

    int price;               // Price in paise
    int originalQuantity;
    int remainingQuantity;

    uint64_t sequenceNumber;

    OrderStatus status;
};

} // namespace orderflow
