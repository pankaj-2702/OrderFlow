
#include "engine/MatchingEngine.hpp"
#include "core/Command.hpp"
#include "core/Order.hpp"
#include "core/Trade.hpp"
#include "core/MarketConfig.hpp"

#include <gtest/gtest.h>

using namespace orderflow;

// ==========================================
// HELPER FUNCTIONS
// ==========================================

// Helper: create an order
Order createOrder(
    uint64_t orderId,
    uint64_t userId,
    Outcome outcome,
    int price,
    int quantity
) {
    Order order{};

    order.orderId = orderId;
    order.userId = userId;
    order.marketId = 1;
    order.outcome = outcome;
    order.price = price;
    order.originalQuantity = quantity;
    order.remainingQuantity = quantity;
    order.sequenceNumber = orderId;
    order.status = OrderStatus::OPEN;

    return order;
}

// Helper: submit an order
void submit(MatchingEngine& engine, const Order& order) {
    engine.process(Command{SubmitOrder{order}});
}

// ==========================================
// 1. Complete matching
// ==========================================

TEST(MatchingEngineTest, CompleteMatch) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 10));

    const auto& trades = engine.getTrades();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].buyOrderId, 2);
    EXPECT_EQ(trades[0].sellOrderId, 1);
    EXPECT_EQ(trades[0].executionPrice, 500);
    EXPECT_EQ(trades[0].quantity, 10);

    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
    EXPECT_FALSE(engine.getOrderBook().getBestAsk().has_value());
}

// ==========================================
// 2. Execution at resting order price
// ==========================================

TEST(MatchingEngineTest, RestingOrderPrice) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));
    submit(engine, createOrder(2, 102, Outcome::YES, 700, 10));

    const auto& trades = engine.getTrades();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].executionPrice, 500);
}

// ==========================================
// 3. Partial fill of incoming BUY
// ==========================================

TEST(MatchingEngineTest, PartialFillIncomingBuy) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 4));
    submit(engine, createOrder(2, 102, Outcome::YES, 700, 10));

    const auto& trades = engine.getTrades();
    const auto& book = engine.getOrderBook();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].quantity, 4);

    ASSERT_EQ(book.getBestBid().value(), 700);
    EXPECT_EQ(book.getBestBidOrder().orderId, 2);
    EXPECT_EQ(book.getBestBidOrder().remainingQuantity, 6);
    EXPECT_EQ(book.getBestBidOrder().status, OrderStatus::PARTIALLY_FILLED);
}

// ==========================================
// 4. Partial fill of resting SELL
// ==========================================

TEST(MatchingEngineTest, PartialFillRestingSell) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));
    submit(engine, createOrder(2, 102, Outcome::YES, 700, 4));

    const auto& trades = engine.getTrades();
    const auto& book = engine.getOrderBook();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].quantity, 4);

    ASSERT_EQ(book.getBestAsk().value(), 500);
    EXPECT_EQ(book.getBestAskOrder().orderId, 1);
    EXPECT_EQ(book.getBestAskOrder().remainingQuantity, 6);
    EXPECT_EQ(book.getBestAskOrder().status, OrderStatus::PARTIALLY_FILLED);
}

// ==========================================
// 5. Match multiple price levels
// ==========================================

TEST(MatchingEngineTest, MatchMultipleAsks) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 3));
    submit(engine, createOrder(2, 102, Outcome::NO, 400, 4));
    submit(engine, createOrder(3, 103, Outcome::YES, 650, 7));

    const auto& trades = engine.getTrades();

    ASSERT_EQ(trades.size(), 2);

    EXPECT_EQ(trades[0].sellOrderId, 1);
    EXPECT_EQ(trades[0].executionPrice, 500);
    EXPECT_EQ(trades[0].quantity, 3);

    EXPECT_EQ(trades[1].sellOrderId, 2);
    EXPECT_EQ(trades[1].executionPrice, 600);
    EXPECT_EQ(trades[1].quantity, 4);
}

// ==========================================
// 6. Price priority
// ==========================================

TEST(MatchingEngineTest, PricePriority) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 600, 5));
    submit(engine, createOrder(2, 102, Outcome::NO, 500, 5));
    submit(engine, createOrder(3, 103, Outcome::YES, 500, 5));

    const auto& trades = engine.getTrades();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].sellOrderId, 1);
    EXPECT_EQ(trades[0].executionPrice, 400);
}

// ==========================================
// 7. FIFO priority at same price
// ==========================================

TEST(MatchingEngineTest, FIFOPriority) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 2));
    submit(engine, createOrder(2, 102, Outcome::NO, 500, 5));
    submit(engine, createOrder(3, 103, Outcome::YES, 500, 3));

    const auto& trades = engine.getTrades();
    const auto& book = engine.getOrderBook();

    ASSERT_EQ(trades.size(), 2);

    EXPECT_EQ(trades[0].sellOrderId, 1);
    EXPECT_EQ(trades[0].quantity, 2);

    EXPECT_EQ(trades[1].sellOrderId, 2);
    EXPECT_EQ(trades[1].quantity, 1);

    EXPECT_EQ(book.getBestAskOrder().orderId, 2);
    EXPECT_EQ(book.getBestAskOrder().remainingQuantity, 4);
}

// ==========================================
// 8. Non-crossing orders
// ==========================================

TEST(MatchingEngineTest, NonCrossingBuy) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));
    submit(engine, createOrder(2, 102, Outcome::YES, 450, 10));

    EXPECT_TRUE(engine.getTrades().empty());

    const auto& book = engine.getOrderBook();

    EXPECT_EQ(book.getBestBid().value(), 450);
    EXPECT_EQ(book.getBestAsk().value(), 500);
}

// ==========================================
// 9. BUY NO matches BUY YES
// ==========================================

TEST(MatchingEngineTest, BuyNoMatchesBuyYes) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 700, 10));
    submit(engine, createOrder(2, 102, Outcome::NO, 300, 10));

    const auto& trades = engine.getTrades();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].buyOrderId, 1);
    EXPECT_EQ(trades[0].sellOrderId, 2);
    EXPECT_EQ(trades[0].executionPrice, 700);
    EXPECT_EQ(trades[0].quantity, 10);
}

// ==========================================
// 10. Resting BUY price determines execution price
// ==========================================

TEST(MatchingEngineTest, SellRestingPrice) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 700, 10));
    submit(engine, createOrder(2, 102, Outcome::NO, 400, 10));

    const auto& trades = engine.getTrades();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].executionPrice, 700);
}

// ==========================================
// 11. Reject zero price
// ==========================================

TEST(MatchingEngineTest, InvalidZeroPrice) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 0, 10));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
}

// ==========================================
// 12. Reject price equal to payoff
// ==========================================

TEST(MatchingEngineTest, InvalidPayoffPrice) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, CONTRACT_PAYOFF, 10));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
}

// ==========================================
// 13. Reject invalid tick size
// ==========================================

TEST(MatchingEngineTest, InvalidTickSize) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 525, 10));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
}

// ==========================================
// 14. Reject zero quantity
// ==========================================

TEST(MatchingEngineTest, InvalidZeroQuantity) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, 0));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
}

// ==========================================
// 15. Reject negative quantity
// ==========================================

TEST(MatchingEngineTest, InvalidNegativeQuantity) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, -5));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
}

// ==========================================
// 16. Trade stores order IDs, not user IDs
// ==========================================

TEST(MatchingEngineTest, TradeUsesOrderIDs) {
    MatchingEngine engine;

    submit(engine, createOrder(1001, 101, Outcome::NO, 500, 5));
    submit(engine, createOrder(2002, 102, Outcome::YES, 500, 5));

    const auto& trades = engine.getTrades();

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].buyOrderId, 2002);
    EXPECT_EQ(trades[0].sellOrderId, 1001);
}

// ==========================================
// 17. Registry retains OPEN order
// ==========================================

TEST(MatchingEngineTest, RegistryRetainsOpenOrder) {
    MatchingEngine engine;

    // Submit BUY YES order
    submit(engine, createOrder(1, 101, Outcome::YES, 500, 10));

    // Retrieve order from registry
    const Order* order = engine.getOrderById(1);

    // Verify registry contains the order
    ASSERT_NE(order, nullptr);

    EXPECT_EQ(order->orderId, 1);
    EXPECT_EQ(order->userId, 101);
    EXPECT_EQ(order->originalQuantity, 10);
    EXPECT_EQ(order->remainingQuantity, 10);
    EXPECT_EQ(order->status, OrderStatus::OPEN);

    // Verify order is also present in OrderBook
    EXPECT_EQ(engine.getOrderBook().getBestBidOrder().orderId, 1);
}


// ==========================================
// 18. Registry retains FILLED order
// ==========================================

TEST(MatchingEngineTest, RegistryRetainsFilledOrder) {
    MatchingEngine engine;

    // Submit BUY NO (canonical SELL YES)
    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    // Submit matching BUY YES
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 10));

    // Retrieve both orders from registry
    const Order* sellOrder = engine.getOrderById(1);
    const Order* buyOrder = engine.getOrderById(2);

    // Both orders must still exist
    ASSERT_NE(sellOrder, nullptr);
    ASSERT_NE(buyOrder, nullptr);

    // Both orders must be completely filled
    EXPECT_EQ(sellOrder->status, OrderStatus::FILLED);
    EXPECT_EQ(buyOrder->status, OrderStatus::FILLED);

    EXPECT_EQ(sellOrder->remainingQuantity, 0);
    EXPECT_EQ(buyOrder->remainingQuantity, 0);

    // Both orders must be removed from the active OrderBook
    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
    EXPECT_FALSE(engine.getOrderBook().getBestAsk().has_value());

    // Verify the trade was recorded
    ASSERT_EQ(engine.getTrades().size(), 1);
    EXPECT_EQ(engine.getTrades()[0].quantity, 10);
}



TEST(MatchingEngineTest, CancelOpenOrder) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, 10));

    // Cancel order
    engine.process(Command{CancelOrder{1}});

    // Order must remain in registry
    const Order* order = engine.getOrderById(1);
    ASSERT_NE(order, nullptr);

    EXPECT_EQ(order->status, OrderStatus::CANCELLED);
    EXPECT_EQ(order->remainingQuantity, 10);

    // Order must disappear from OrderBook
    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
}



TEST(MatchingEngineTest, CancelPartiallyFilledOrder) {
    MatchingEngine engine;

    // Resting SELL order: 10 contracts
    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    // Match 4 contracts
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 4));

    // Verify partial fill
    const Order* orderBefore = engine.getOrderById(1);
    ASSERT_NE(orderBefore, nullptr);
    ASSERT_EQ(orderBefore->remainingQuantity, 6);
    ASSERT_EQ(orderBefore->status, OrderStatus::PARTIALLY_FILLED);

    // Cancel remaining quantity
    engine.process(Command{CancelOrder{1}});

    const Order* orderAfter = engine.getOrderById(1);
    ASSERT_NE(orderAfter, nullptr);

    EXPECT_EQ(orderAfter->status, OrderStatus::CANCELLED);
    EXPECT_EQ(orderAfter->remainingQuantity, 6);

    // No active SELL order should remain
    EXPECT_FALSE(engine.getOrderBook().getBestAsk().has_value());
}


TEST(MatchingEngineTest, CannotCancelFilledOrder) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 10));

    // Both orders are filled
    const Order* order = engine.getOrderById(1);
    ASSERT_NE(order, nullptr);
    ASSERT_EQ(order->status, OrderStatus::FILLED);

    // Attempt cancellation
    engine.process(Command{CancelOrder{1}});

    // Status must remain FILLED
    order = engine.getOrderById(1);
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->status, OrderStatus::FILLED);
    EXPECT_EQ(order->remainingQuantity, 0);

    // Trade must remain recorded
    EXPECT_EQ(engine.getTrades().size(), 1);
}



 
// ==========================================
// 22. Cancel non-existent order
// ==========================================

TEST(MatchingEngineTest, CancelNonExistentOrder) {
    MatchingEngine engine;

    // Submit an unrelated order
    submit(engine, createOrder(1, 101, Outcome::YES, 500, 10));

    // Try cancelling an order that doesn't exist
    engine.process(Command{CancelOrder{999}});

    // Existing order must remain unchanged
    const Order* order = engine.getOrderById(1);

    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->status, OrderStatus::OPEN);
    EXPECT_EQ(order->remainingQuantity, 10);

    EXPECT_EQ(engine.getOrderBook().getBestBidOrder().orderId, 1);
}


// ==========================================
// 23. Cancel an already CANCELLED order
// ==========================================

TEST(MatchingEngineTest, CancelAlreadyCancelledOrder) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, 10));

    // First cancellation
    engine.process(Command{CancelOrder{1}});

    const Order* order = engine.getOrderById(1);
    ASSERT_NE(order, nullptr);
    ASSERT_EQ(order->status, OrderStatus::CANCELLED);

    // Second cancellation
    engine.process(Command{CancelOrder{1}});

    // Status and remaining quantity must remain unchanged
    order = engine.getOrderById(1);

    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->status, OrderStatus::CANCELLED);
    EXPECT_EQ(order->remainingQuantity, 10);

    EXPECT_FALSE(engine.getOrderBook().getBestBid().has_value());
}


// ==========================================
// 24. Cancelled order must not match later
// ==========================================

TEST(MatchingEngineTest, CancelledOrderCannotMatchLater) {
    MatchingEngine engine;

    // Submit BUY YES order
    submit(engine, createOrder(1, 101, Outcome::YES, 500, 10));

    // Cancel it
    engine.process(Command{CancelOrder{1}});

    // Submit matching SELL YES internally (BUY NO)
    submit(engine, createOrder(2, 102, Outcome::NO, 500, 10));

    // No trade should occur
    EXPECT_TRUE(engine.getTrades().empty());

    // Cancelled order must retain its status
    const Order* order = engine.getOrderById(1);

    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->status, OrderStatus::CANCELLED);

    // New order should remain active
    EXPECT_EQ(engine.getOrderBook().getBestAsk().value(), 500);
    EXPECT_EQ(engine.getOrderBook().getBestAskOrder().orderId, 2);
}


// ==========================================
// 25. Cancellation must preserve previous trades
// ==========================================

TEST(MatchingEngineTest, CancellationPreservesPreviousTrades) {
    MatchingEngine engine;

    // First order rests in the book
    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    // Second order partially fills the first order
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 4));

    ASSERT_EQ(engine.getTrades().size(), 1);
    EXPECT_EQ(engine.getTrades()[0].quantity, 4);

    // Cancel remaining quantity of first order
    engine.process(Command{CancelOrder{1}});

    // Previous trade must remain recorded
    ASSERT_EQ(engine.getTrades().size(), 1);
    EXPECT_EQ(engine.getTrades()[0].buyOrderId, 2);
    EXPECT_EQ(engine.getTrades()[0].sellOrderId, 1);
    EXPECT_EQ(engine.getTrades()[0].quantity, 4);

    // Cancelled order retains its remaining quantity
    const Order* order = engine.getOrderById(1);

    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->status, OrderStatus::CANCELLED);
    EXPECT_EQ(order->remainingQuantity, 6);
}



TEST(MatchingEngineTest, AsyncSubmitOrderReturnsSuccess) {
    MatchingEngine engine;

    Order order{
        101,                  // orderId
        1,                    // userId
        1,                    // marketId
        Outcome::YES,
        Side::BUY,
        500,                  // canonicalPrice
        500,                  // price (₹5)
        10,                   // originalQuantity
        10,                   // remainingQuantity
        1,                    // sequenceNumber
        OrderStatus::OPEN
    };

    Command command{SubmitOrder{order}};

    auto future = engine.enqueue(command);

    CommandResult result = future.get();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(result.orderId, 101);
    EXPECT_EQ(result.message, "Order accepted");
}



TEST(MatchingEngineTest, AsyncInvalidOrderReturnsFailure) {
    MatchingEngine engine;

    Order order{
        102, 1, 1,
        Outcome::YES,
        Side::BUY,
        525,                  // Invalid tick size
        525,
        10,
        10,
        1,
        OrderStatus::OPEN
    };

    Command command{SubmitOrder{order}};

    auto future = engine.enqueue(command);

    CommandResult result = future.get();

    EXPECT_FALSE(result.success);
    EXPECT_EQ(result.orderId, 102);
}



TEST(MatchingEngineTest, AsyncMultipleCommandsReturnResults) {
    MatchingEngine engine;

    Order order1{
        201, 1, 1, Outcome::YES, Side::BUY,
        500, 500, 10, 10, 1, OrderStatus::OPEN
    };

    Order order2{
        202, 2, 1, Outcome::YES, Side::BUY,
        550, 550, 5, 5, 2, OrderStatus::OPEN
    };

    auto future1 = engine.enqueue(Command{SubmitOrder{order1}});
    auto future2 = engine.enqueue(Command{SubmitOrder{order2}});

    CommandResult result1 = future1.get();
    CommandResult result2 = future2.get();

    EXPECT_TRUE(result1.success);
    EXPECT_TRUE(result2.success);

    EXPECT_EQ(result1.orderId, 201);
    EXPECT_EQ(result2.orderId, 202);
}
