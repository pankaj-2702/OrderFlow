
#include "book/OrderBook.hpp"

#include <iostream>
#include <cassert>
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

void testSingleBuyOrder() {
    OrderBook book;

    addBuyOrder(book, 1, 500);

    assert(book.getBestBid().value() == 500);

    std::cout << "Test 1 passed: Single BUY order\n";
}


// ==========================================
// TEST 2: Highest BUY price
// ==========================================

void testHighestBuyPrice() {
    OrderBook book;

    addBuyOrder(book, 1, 500);
    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 3, 400);

    assert(book.getBestBid().value() == 600);

    std::cout << "Test 2 passed: Highest BUY price\n";
}


// ==========================================
// TEST 3: BUY FIFO ordering
// ==========================================

void testBuyFIFO() {
    OrderBook book;

    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 4, 600);

    assert(book.getBestBidOrder().orderId == 2);

    std::cout << "Test 3 passed: BUY FIFO ordering\n";
}


// ==========================================
// TEST 4: Remove best BUY order
// ==========================================

void testRemoveBestBuyOrder() {
    OrderBook book;

    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 4, 600);

    book.removeBestBidOrder();

    assert(book.getBestBidOrder().orderId == 4);

    std::cout << "Test 4 passed: Remove best BUY order\n";
}


// ==========================================
// TEST 5: Remove empty BUY price level
// ==========================================

void testRemoveEmptyBuyPriceLevel() {
    OrderBook book;

    addBuyOrder(book, 1, 500);
    addBuyOrder(book, 2, 600);

    book.removeBestBidOrder();

    assert(book.getBestBid().value() == 500);

    std::cout << "Test 5 passed: Remove empty BUY price level\n";
}


// ==========================================
// TEST 6: Lowest SELL price
// ==========================================

void testLowestSellPrice() {
    OrderBook book;

    addSellOrder(book, 5, 700);
    addSellOrder(book, 6, 400);
    addSellOrder(book, 7, 600);

    assert(book.getBestAsk().value() == 400);
    assert(book.getBestAskOrder().orderId == 6);

    std::cout << "Test 6 passed: Lowest SELL price\n";
}


// ==========================================
// TEST 7: SELL FIFO ordering
// ==========================================

void testSellFIFO() {
    OrderBook book;

    addSellOrder(book, 6, 400);
    addSellOrder(book, 8, 400);

    assert(book.getBestAskOrder().orderId == 6);

    std::cout << "Test 7 passed: SELL FIFO ordering\n";
}


// ==========================================
// TEST 8: Remove best SELL order
// ==========================================

void testRemoveBestSellOrder() {
    OrderBook book;

    addSellOrder(book, 6, 400);
    addSellOrder(book, 8, 400);
    addSellOrder(book, 7, 600);

    book.removeBestAskOrder();

    assert(book.getBestAskOrder().orderId == 8);

    std::cout << "Test 8 passed: Remove best SELL order\n";
}


// ==========================================
// TEST 9: Remove empty SELL price level
// ==========================================

void testRemoveEmptySellPriceLevel() {
    OrderBook book;

    addSellOrder(book, 5, 700);
    addSellOrder(book, 6, 400);
    addSellOrder(book, 7, 600);
    addSellOrder(book, 8, 400);

    book.removeBestAskOrder();
    book.removeBestAskOrder();

    assert(book.getBestAsk().value() == 600);
    assert(book.getBestAskOrder().orderId == 7);

    std::cout << "Test 9 passed: Remove empty SELL price level\n";
}


// ==========================================
// TEST 10: Cancel BUY order from middle of FIFO
// ==========================================

void testCancelMiddleBuyOrder() {
    OrderBook book;

    addBuyOrder(book, 1, 600);
    addBuyOrder(book, 2, 600);
    addBuyOrder(book, 3, 600);

    assert(book.cancelOrder(2) == true);

    assert(book.getBestBidOrder().orderId == 1);

    book.removeBestBidOrder();

    assert(book.getBestBidOrder().orderId == 3);

    std::cout << "Test 10 passed: Cancel middle BUY order\n";
}


// ==========================================
// TEST 11: Cancel only order at a BUY price level
// ==========================================

void testCancelOnlyBuyOrderAtPriceLevel() {
    OrderBook book;

    addBuyOrder(book, 1, 500);
    addBuyOrder(book, 2, 600);

    assert(book.cancelOrder(2) == true);

    assert(book.getBestBid().value() == 500);

    std::cout << "Test 11 passed: Cancel only BUY order at price level\n";
}


// ==========================================
// TEST 12: Cancel SELL order
// ==========================================

void testCancelSellOrder() {
    OrderBook book;

    addSellOrder(book, 1, 400);
    addSellOrder(book, 2, 500);

    assert(book.cancelOrder(1) == true);

    assert(book.getBestAsk().value() == 500);
    assert(book.getBestAskOrder().orderId == 2);

    std::cout << "Test 12 passed: Cancel SELL order\n";
}


// ==========================================
// TEST 13: Cancel non-existent order
// ==========================================

void testCancelNonExistentOrder() {
    OrderBook book;

    addBuyOrder(book, 1, 500);

    assert(book.cancelOrder(999) == false);

    assert(book.getBestBid().value() == 500);

    std::cout << "Test 13 passed: Cancel non-existent order\n";
}


// ==========================================
// TEST 14: Removed order must not remain in index
// ==========================================

void testRemovedOrderNotInIndex() {
    OrderBook book;

    addBuyOrder(book, 1, 600);
    addBuyOrder(book, 2, 500);

    book.removeBestBidOrder();

    // Order 1 was removed by matching-style removal.
    // It must no longer be cancellable.
    assert(book.cancelOrder(1) == false);

    assert(book.getBestBid().value() == 500);

    std::cout << "Test 14 passed: Removed order not in index\n";
}


// ==========================================
// MAIN
// ==========================================

int main() {

    testSingleBuyOrder();
    testHighestBuyPrice();
    testBuyFIFO();
    testRemoveBestBuyOrder();
    testRemoveEmptyBuyPriceLevel();

    testLowestSellPrice();
    testSellFIFO();
    testRemoveBestSellOrder();
    testRemoveEmptySellPriceLevel();

    testCancelMiddleBuyOrder();
    testCancelOnlyBuyOrderAtPriceLevel();
    testCancelSellOrder();
    testCancelNonExistentOrder();
    testRemovedOrderNotInIndex();

    std::cout << "\nAll 14 OrderBook tests passed!\n";

    return 0;
}
