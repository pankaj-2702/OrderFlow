
#include "engine/MatchingEngine.hpp"
#include "core/Command.hpp"
#include "core/Order.hpp"
#include "core/Trade.hpp"
#include "core/MarketConfig.hpp"
#include "book/OrderBookSnapshot.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <future>
#include <thread>
#include <vector>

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


// Helpers for reading the value-based OrderBookSnapshot.
std::optional<int> snapshotBestBidPrice(const OrderBookSnapshot& book) {
    if (book.bids.empty()) return std::nullopt;
    return book.bids.front().price;
}
std::optional<int> snapshotBestAskPrice(const OrderBookSnapshot& book) {
    if (book.asks.empty()) return std::nullopt;
    return book.asks.front().price;
}
Order snapshotBestBidOrder(const OrderBookSnapshot& book) {
    return book.bids.front().orders.front();
}
Order snapshotBestAskOrder(const OrderBookSnapshot& book) {
    return book.asks.front().orders.front();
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

    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
    EXPECT_FALSE(snapshotBestAskPrice(engine.getOrderBook()).has_value());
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

    ASSERT_EQ(snapshotBestBidPrice(book).value(), 700);
    EXPECT_EQ(snapshotBestBidOrder(book).orderId, 2);
    EXPECT_EQ(snapshotBestBidOrder(book).remainingQuantity, 6);
    EXPECT_EQ(snapshotBestBidOrder(book).status, OrderStatus::PARTIALLY_FILLED);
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

    ASSERT_EQ(snapshotBestAskPrice(book).value(), 500);
    EXPECT_EQ(snapshotBestAskOrder(book).orderId, 1);
    EXPECT_EQ(snapshotBestAskOrder(book).remainingQuantity, 6);
    EXPECT_EQ(snapshotBestAskOrder(book).status, OrderStatus::PARTIALLY_FILLED);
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

    EXPECT_EQ(snapshotBestAskOrder(book).orderId, 2);
    EXPECT_EQ(snapshotBestAskOrder(book).remainingQuantity, 4);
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

    EXPECT_EQ(snapshotBestBidPrice(book).value(), 450);
    EXPECT_EQ(snapshotBestAskPrice(book).value(), 500);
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
    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
}

// ==========================================
// 12. Reject price equal to payoff
// ==========================================

TEST(MatchingEngineTest, InvalidPayoffPrice) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, CONTRACT_PAYOFF, 10));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
}

// ==========================================
// 13. Reject invalid tick size
// ==========================================

TEST(MatchingEngineTest, InvalidTickSize) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 525, 10));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
}

// ==========================================
// 14. Reject zero quantity
// ==========================================

TEST(MatchingEngineTest, InvalidZeroQuantity) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, 0));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
}

// ==========================================
// 15. Reject negative quantity
// ==========================================

TEST(MatchingEngineTest, InvalidNegativeQuantity) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, -5));

    EXPECT_TRUE(engine.getTrades().empty());
    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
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
    auto order = engine.getOrderById(1);

    // Verify registry contains the order
    ASSERT_TRUE(order.has_value());

    EXPECT_EQ(order->orderId, 1);
    EXPECT_EQ(order->userId, 101);
    EXPECT_EQ(order->originalQuantity, 10);
    EXPECT_EQ(order->remainingQuantity, 10);
    EXPECT_EQ(order->status, OrderStatus::OPEN);

    // Verify order is also present in OrderBook
    EXPECT_EQ(snapshotBestBidOrder(engine.getOrderBook()).orderId, 1);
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
    auto sellOrder = engine.getOrderById(1);
    auto buyOrder = engine.getOrderById(2);

    // Both orders must still exist
    ASSERT_TRUE(sellOrder.has_value());
    ASSERT_TRUE(buyOrder.has_value());

    // Both orders must be completely filled
    EXPECT_EQ(sellOrder->status, OrderStatus::FILLED);
    EXPECT_EQ(buyOrder->status, OrderStatus::FILLED);

    EXPECT_EQ(sellOrder->remainingQuantity, 0);
    EXPECT_EQ(buyOrder->remainingQuantity, 0);

    // Both orders must be removed from the active OrderBook
    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
    EXPECT_FALSE(snapshotBestAskPrice(engine.getOrderBook()).has_value());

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
    auto order = engine.getOrderById(1);
    ASSERT_TRUE(order.has_value());

    EXPECT_EQ(order->status, OrderStatus::CANCELLED);
    EXPECT_EQ(order->remainingQuantity, 10);

    // Order must disappear from OrderBook
    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
}



TEST(MatchingEngineTest, CancelPartiallyFilledOrder) {
    MatchingEngine engine;

    // Resting SELL order: 10 contracts
    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    // Match 4 contracts
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 4));

    // Verify partial fill
    auto orderBefore = engine.getOrderById(1);
    ASSERT_TRUE(orderBefore.has_value());
    ASSERT_EQ(orderBefore->remainingQuantity, 6);
    ASSERT_EQ(orderBefore->status, OrderStatus::PARTIALLY_FILLED);

    // Cancel remaining quantity
    engine.process(Command{CancelOrder{1}});

    auto orderAfter = engine.getOrderById(1);
    ASSERT_TRUE(orderAfter.has_value());

    EXPECT_EQ(orderAfter->status, OrderStatus::CANCELLED);
    EXPECT_EQ(orderAfter->remainingQuantity, 6);

    // No active SELL order should remain
    EXPECT_FALSE(snapshotBestAskPrice(engine.getOrderBook()).has_value());
}


TEST(MatchingEngineTest, CannotCancelFilledOrder) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 10));

    // Both orders are filled
    auto order = engine.getOrderById(1);
    ASSERT_TRUE(order.has_value());
    ASSERT_EQ(order->status, OrderStatus::FILLED);

    // Attempt cancellation
    engine.process(Command{CancelOrder{1}});

    // Status must remain FILLED
    order = engine.getOrderById(1);
    ASSERT_TRUE(order.has_value());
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
    auto order = engine.getOrderById(1);

    ASSERT_TRUE(order.has_value());
    EXPECT_EQ(order->status, OrderStatus::OPEN);
    EXPECT_EQ(order->remainingQuantity, 10);

    EXPECT_EQ(snapshotBestBidOrder(engine.getOrderBook()).orderId, 1);
}


// ==========================================
// 23. Cancel an already CANCELLED order
// ==========================================

TEST(MatchingEngineTest, CancelAlreadyCancelledOrder) {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, 10));

    // First cancellation
    engine.process(Command{CancelOrder{1}});

    auto order = engine.getOrderById(1);
    ASSERT_TRUE(order.has_value());
    ASSERT_EQ(order->status, OrderStatus::CANCELLED);

    // Second cancellation
    engine.process(Command{CancelOrder{1}});

    // Status and remaining quantity must remain unchanged
    order = engine.getOrderById(1);

    ASSERT_TRUE(order.has_value());
    EXPECT_EQ(order->status, OrderStatus::CANCELLED);
    EXPECT_EQ(order->remainingQuantity, 10);

    EXPECT_FALSE(snapshotBestBidPrice(engine.getOrderBook()).has_value());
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
    auto order = engine.getOrderById(1);

    ASSERT_TRUE(order.has_value());
    EXPECT_EQ(order->status, OrderStatus::CANCELLED);

    // New order should remain active
    EXPECT_EQ(snapshotBestAskPrice(engine.getOrderBook()).value(), 500);
    EXPECT_EQ(snapshotBestAskOrder(engine.getOrderBook()).orderId, 2);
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
    auto order = engine.getOrderById(1);

    ASSERT_TRUE(order.has_value());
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


// ==========================================
// 29. CONCURRENT READERS WHILE WORKER PROCESSES QUEUED COMMANDS
// ==========================================

TEST(MatchingEngineTest, ConcurrentReadersWhileWorkerProcessesCommands) {
    MatchingEngine engine;

    constexpr uint64_t pairCount = 500;
    constexpr uint64_t commandCount = pairCount * 2;

    std::atomic<bool> allCommandsCompleted{false};
    std::atomic<uint64_t> readIterations{0};

    constexpr int readerCount = 4;
    std::vector<std::thread> readers;
    readers.reserve(readerCount);

    for (int i = 0; i < readerCount; ++i) {
        readers.emplace_back([&]() {
            while (!allCommandsCompleted.load(std::memory_order_acquire)) {
                // Both getters take shared locks and return independent values.
                const auto trades = engine.getTrades();
                const auto order = engine.getOrderById(1);
                const auto book = engine.getOrderBook();
                (void)book;
                (void)trades;
                (void)order;

                readIterations.fetch_add(1, std::memory_order_relaxed);
            }

            // One final read after all queued commands have completed.
            const auto finalTrades = engine.getTrades();
            const auto finalOrder = engine.getOrderById(1);
            (void)finalTrades;
            (void)finalOrder;
            readIterations.fetch_add(1, std::memory_order_relaxed);
        });
    }

    std::vector<std::future<CommandResult>> results;
    results.reserve(commandCount);

    // Each NO order normalizes to SELL YES. The following YES order crosses it.
    for (uint64_t i = 0; i < pairCount; ++i) {
        const uint64_t sellOrderId = (i * 2) + 1;
        const uint64_t buyOrderId = (i * 2) + 2;

        const Order sellOrder = createOrder(
            sellOrderId, sellOrderId + 1000, Outcome::NO, 500, 1);
        const Order buyOrder = createOrder(
            buyOrderId, buyOrderId + 1000, Outcome::YES, 500, 1);

        results.push_back(engine.enqueue(Command{SubmitOrder{sellOrder}}));
        results.push_back(engine.enqueue(Command{SubmitOrder{buyOrder}}));
    }

    // Each future becomes ready only after the worker has processed its command.
    for (auto& future : results) {
        const CommandResult result = future.get();
        EXPECT_TRUE(result.success) << result.message;
    }

    allCommandsCompleted.store(true, std::memory_order_release);

    for (auto& reader : readers) {
        reader.join();
    }

    EXPECT_GT(readIterations.load(std::memory_order_relaxed), 0);

    const auto finalTrades = engine.getTrades();
    ASSERT_EQ(finalTrades.size(), pairCount);

    for (const auto& trade : finalTrades) {
        EXPECT_EQ(trade.quantity, 1);
    }

    for (uint64_t orderId = 1; orderId <= commandCount; ++orderId) {
        const auto order = engine.getOrderById(orderId);
        ASSERT_TRUE(order.has_value());
        EXPECT_EQ(order->status, OrderStatus::FILLED);
        EXPECT_EQ(order->remainingQuantity, 0);
    }
}
