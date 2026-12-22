
#include "book/OrderBook.hpp"

#include <gtest/gtest.h>
#include <cstdint>
#include <deque>

using namespace orderflow;

// ==========================================
// TEST FIXTURE
// ==========================================

class OrderBookTest : public ::testing::Test {
protected:
    // Owns all Order objects for the lifetime of the test.
    // Declare orders before book so book is destroyed first.
    std::deque<Order> orders;
    OrderBook book;

    void addBuyOrder(uint64_t id, int price) {
        orders.emplace_back();
        Order& order = orders.back();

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

    void addSellOrder(uint64_t id, int price) {
        orders.emplace_back();
        Order& order = orders.back();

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
};

// ==========================================
// SETUP FIXTURE
// ==========================================

class OrderBookSetupTest : public OrderBookTest {
protected:
    void SetUp() override {
        addBuyOrder(1, 500);
        addBuyOrder(2, 600);
    }
};

TEST_F(OrderBookSetupTest, SetUpInitializesOrders) {
    EXPECT_EQ(book.getBestBid().value(), 600);
    EXPECT_EQ(book.getBestBidOrder().orderId, 2);
}

// ==========================================
// TEST 1: Single BUY order
// ==========================================

TEST_F(OrderBookTest, SingleBuyOrder) {
    addBuyOrder(1, 500);

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 2: Highest BUY price
// ==========================================

TEST_F(OrderBookTest, HighestBuyPrice) {
    addBuyOrder(1, 500);
    addBuyOrder(2, 600);
    addBuyOrder(3, 400);

    ASSERT_EQ(book.getBestBid().value(), 600);
}

// ==========================================
// TEST 3: BUY FIFO ordering
// ==========================================

TEST_F(OrderBookTest, BuyFIFO) {
    addBuyOrder(2, 600);
    addBuyOrder(4, 600);

    ASSERT_EQ(book.getBestBidOrder().orderId, 2);
}

// ==========================================
// TEST 4: Remove best BUY order
// ==========================================

TEST_F(OrderBookTest, RemoveBestBuyOrder) {
    addBuyOrder(2, 600);
    addBuyOrder(4, 600);

    book.removeBestBidOrder();

    ASSERT_EQ(book.getBestBidOrder().orderId, 4);
}

// ==========================================
// TEST 5: Remove empty BUY price level
// ==========================================

TEST_F(OrderBookTest, RemoveEmptyBuyPriceLevel) {
    addBuyOrder(1, 500);
    addBuyOrder(2, 600);

    book.removeBestBidOrder();

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 6: Lowest SELL price
// ==========================================

TEST_F(OrderBookTest, LowestSellPrice) {
    addSellOrder(5, 700);
    addSellOrder(6, 400);
    addSellOrder(7, 600);

    ASSERT_EQ(book.getBestAsk().value(), 400);
    ASSERT_EQ(book.getBestAskOrder().orderId, 6);
}

// ==========================================
// TEST 7: SELL FIFO ordering
// ==========================================

TEST_F(OrderBookTest, SellFIFO) {
    addSellOrder(6, 400);
    addSellOrder(8, 400);

    ASSERT_EQ(book.getBestAskOrder().orderId, 6);
}

// ==========================================
// TEST 8: Remove best SELL order
// ==========================================

TEST_F(OrderBookTest, RemoveBestSellOrder) {
    addSellOrder(6, 400);
    addSellOrder(8, 400);
    addSellOrder(7, 600);

    book.removeBestAskOrder();

    ASSERT_EQ(book.getBestAskOrder().orderId, 8);
}

// ==========================================
// TEST 9: Remove empty SELL price level
// ==========================================

TEST_F(OrderBookTest, RemoveEmptySellPriceLevel) {
    addSellOrder(5, 700);
    addSellOrder(6, 400);
    addSellOrder(7, 600);
    addSellOrder(8, 400);

    book.removeBestAskOrder();
    book.removeBestAskOrder();

    ASSERT_EQ(book.getBestAsk().value(), 600);
    ASSERT_EQ(book.getBestAskOrder().orderId, 7);
}

// ==========================================
// TEST 10: Cancel BUY order from middle of FIFO
// ==========================================

TEST_F(OrderBookTest, CancelMiddleBuyOrder) {
    addBuyOrder(1, 600);
    addBuyOrder(2, 600);
    addBuyOrder(3, 600);

    ASSERT_TRUE(book.cancelOrder(2));
    ASSERT_EQ(book.getBestBidOrder().orderId, 1);

    book.removeBestBidOrder();

    ASSERT_EQ(book.getBestBidOrder().orderId, 3);
}

// ==========================================
// TEST 11: Cancel only order at a BUY price level
// ==========================================

TEST_F(OrderBookTest, CancelOnlyBuyOrderAtPriceLevel) {
    addBuyOrder(1, 500);
    addBuyOrder(2, 600);

    ASSERT_TRUE(book.cancelOrder(2));

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 12: Cancel SELL order
// ==========================================

TEST_F(OrderBookTest, CancelSellOrder) {
    addSellOrder(1, 400);
    addSellOrder(2, 500);

    ASSERT_TRUE(book.cancelOrder(1));

    ASSERT_EQ(book.getBestAsk().value(), 500);
    ASSERT_EQ(book.getBestAskOrder().orderId, 2);
}

// ==========================================
// TEST 13: Cancel non-existent order
// ==========================================

TEST_F(OrderBookTest, CancelNonExistentOrder) {
    addBuyOrder(1, 500);

    ASSERT_FALSE(book.cancelOrder(999));

    ASSERT_EQ(book.getBestBid().value(), 500);
}

// ==========================================
// TEST 14: Removed order must not remain in index
// ==========================================

TEST_F(OrderBookTest, RemovedOrderNotInIndex) {
    addBuyOrder(1, 600);
    addBuyOrder(2, 500);

    book.removeBestBidOrder();

    ASSERT_FALSE(book.cancelOrder(1));
    ASSERT_EQ(book.getBestBid().value(), 500);
}
