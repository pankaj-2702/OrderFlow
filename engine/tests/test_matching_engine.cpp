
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
