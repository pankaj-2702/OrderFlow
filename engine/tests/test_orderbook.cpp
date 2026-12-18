
#include "book/OrderBook.hpp"

#include <gtest/gtest.h>
#include <cstdint>

using namespace orderflow;

// ==========================================
// HELPER FUNCTIONS
// ==========================================

void addBuyOrder(OrderBook& book, uint64_t id, int price) {
    Order order{};

    order.orderId = id;
    order.userId = 101;
    order.marketId = 1;
    order.outcome = Outcome::YES;
    order.price = price;

    order.canonicalSide = Side::BUY;
    order.canonicalPrice = price;

    order.originalQuantity = 10;
    order.remainingQuantity = 10;
    order.sequenceNumber = id;
    order.status = OrderStatus::OPEN;

    book.addOrder(order);
}

void addSellOrder(OrderBook& book, uint64_t id, int price) {
    Order order{};

    order.orderId = id;
    order.userId = 101;
    order.marketId = 1;
    order.outcome = Outcome::NO;
    order.price = price;

    order.canonicalSide = Side::SELL;
    order.canonicalPrice = price;

    order.originalQuantity = 10;
    order.remainingQuantity = 10;
    order.sequenceNumber = id;
    order.status = OrderStatus::OPEN;

    book.addOrder(order);
}

// ==========================================
// TEST 1: Single BUY order
// ==========================================

TEST(OrderBookTest, SingleBuyOrder) {
    OrderBook book;

    addBuyOrder(book, 1, 500);

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 2: Highest BUY price
// ==========================================

TEST(OrderBookTest, HighestBuyPrice) {
    OrderBook book;

    addBuyOrder(book, 1, 500);
    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 3, 400);

    ASSERT_EQ(book.getBestBid().value(), 600);
}

// ==========================================
// TEST 3: BUY FIFO ordering
// ==========================================

TEST(OrderBookTest, BuyFIFO) {
    OrderBook book;

    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 4, 600);

    ASSERT_EQ(book.getBestBidOrder().orderId, 2);
}

// ==========================================
// TEST 4: Remove best BUY order
// ==========================================

TEST(OrderBookTest, RemoveBestBuyOrder) {
    OrderBook book;

    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 4, 600);

    book.removeBestBidOrder();

    ASSERT_EQ(book.getBestBidOrder().orderId, 4);
}

// ==========================================
// TEST 5: Remove empty BUY price level
// ==========================================

TEST(OrderBookTest, RemoveEmptyBuyPriceLevel) {
    OrderBook book;

    addBuyOrder(book, 1, 500);
    addBuyOrder(book, 2, 600);

    book.removeBestBidOrder();

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 6: Lowest SELL price
// ==========================================

TEST(OrderBookTest, LowestSellPrice) {
    OrderBook book;

    addSellOrder(book, 5, 700);
    addSellOrder(book, 6, 400);
    addSellOrder(book, 7, 600);

    ASSERT_EQ(book.getBestAsk().value(), 400);
    ASSERT_EQ(book.getBestAskOrder().orderId, 6);
}

// ==========================================
// TEST 7: SELL FIFO ordering
// ==========================================

TEST(OrderBookTest, SellFIFO) {
    OrderBook book;

    addSellOrder(book, 6, 400);
    addSellOrder(book, 8, 400);

    ASSERT_EQ(book.getBestAskOrder().orderId, 6);
}

// ==========================================
// TEST 8: Remove best SELL order
// ==========================================

TEST(OrderBookTest, RemoveBestSellOrder) {
    OrderBook book;

    addSellOrder(book, 6, 400);
    addSellOrder(book, 8, 400);
    addSellOrder(book, 7, 600);

    book.removeBestAskOrder();

    ASSERT_EQ(book.getBestAskOrder().orderId, 8);
}

// ==========================================
// TEST 9: Remove empty SELL price level
// ==========================================

TEST(OrderBookTest, RemoveEmptySellPriceLevel) {
    OrderBook book;

    addSellOrder(book, 5, 700);
    addSellOrder(book, 6, 400);
    addSellOrder(book, 7, 600);
    addSellOrder(book, 8, 400);

    book.removeBestAskOrder();
    book.removeBestAskOrder();

    ASSERT_EQ(book.getBestAsk().value(), 600);
    ASSERT_EQ(book.getBestAskOrder().orderId, 7);
}

// ==========================================
// TEST 10: Cancel BUY order from middle of FIFO
// ==========================================

TEST(OrderBookTest, CancelMiddleBuyOrder) {
    OrderBook book;

    addBuyOrder(book, 1, 600);
    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 3, 600);

    ASSERT_TRUE(book.cancelOrder(2));
    ASSERT_EQ(book.getBestBidOrder().orderId, 1);

    book.removeBestBidOrder();

    ASSERT_EQ(book.getBestBidOrder().orderId, 3);
}

// ==========================================
// TEST 11: Cancel only order at a BUY price level
// ==========================================

TEST(OrderBookTest, CancelOnlyBuyOrderAtPriceLevel) {
    OrderBook book;

    addBuyOrder(book, 1, 500);
    addBuyOrder(book, 2, 600);

    ASSERT_TRUE(book.cancelOrder(2));

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 12: Cancel SELL order
// ==========================================

TEST(OrderBookTest, CancelSellOrder) {
    OrderBook book;

    addSellOrder(book, 1, 400);
    addSellOrder(book, 2, 500);

    ASSERT_TRUE(book.cancelOrder(1));

    ASSERT_EQ(book.getBestAsk().value(), 500);
    ASSERT_EQ(book.getBestAskOrder().orderId, 2);
}

// ==========================================
// TEST 13: Cancel non-existent order
// ==========================================

TEST(OrderBookTest, CancelNonExistentOrder) {
    OrderBook book;

    addBuyOrder(book, 1, 500);

    ASSERT_FALSE(book.cancelOrder(999));

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 14: Removed order must not remain in index
// ==========================================

TEST(OrderBookTest, RemovedOrderNotInIndex) {
    OrderBook book;

    addBuyOrder(book, 1, 600);
    addBuyOrder(book, 2, 500);

    book.removeBestBidOrder();

    ASSERT_FALSE(book.cancelOrder(1));
    ASSERT_EQ(book.getBestBid().value(), 500);
}
