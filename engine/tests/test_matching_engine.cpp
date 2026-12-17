
#include "engine/MatchingEngine.hpp"
#include "core/Command.hpp"
#include "core/Order.hpp"
#include "core/Trade.hpp"
#include "core/MarketConfig.hpp"

#include <cassert>
#include <iostream>

using namespace orderflow;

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


// 1. Complete matching
void test_complete_match() {
    MatchingEngine engine;

    // BUY NO at ₹5 -> SELL YES at ₹5
    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    // BUY YES at ₹5
    submit(engine, createOrder(2, 102, Outcome::YES, 500, 10));

    const auto& trades = engine.getTrades();

    assert(trades.size() == 1);
    assert(trades[0].buyOrderId == 2);
    assert(trades[0].sellOrderId == 1);
    assert(trades[0].executionPrice == 500);
    assert(trades[0].quantity == 10);

    assert(!engine.getOrderBook().getBestBid().has_value());
    assert(!engine.getOrderBook().getBestAsk().has_value());
}


// 2. Execution at resting order price
void test_resting_order_price() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    // Incoming BUY YES at ₹7
    submit(engine, createOrder(2, 102, Outcome::YES, 700, 10));

    const auto& trades = engine.getTrades();

    assert(trades.size() == 1);
    assert(trades[0].executionPrice == 500);
}


// 3. Partial fill of incoming BUY
void test_partial_fill_incoming_buy() {
    MatchingEngine engine;

    // Resting SELL: quantity 4
    submit(engine, createOrder(1, 101, Outcome::NO, 500, 4));

    // Incoming BUY: quantity 10
    submit(engine, createOrder(2, 102, Outcome::YES, 700, 10));

    const auto& trades = engine.getTrades();
    const auto& book = engine.getOrderBook();

    assert(trades.size() == 1);
    assert(trades[0].quantity == 4);

    assert(book.getBestBid().value() == 700);
    assert(book.getBestBidOrder().orderId == 2);
    assert(book.getBestBidOrder().remainingQuantity == 6);
    assert(book.getBestBidOrder().status == OrderStatus::PARTIALLY_FILLED);
}


// 4. Partial fill of resting SELL
void test_partial_fill_resting_sell() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    submit(engine, createOrder(2, 102, Outcome::YES, 700, 4));

    const auto& trades = engine.getTrades();
    const auto& book = engine.getOrderBook();

    assert(trades.size() == 1);
    assert(trades[0].quantity == 4);

    assert(book.getBestAsk().value() == 500);
    assert(book.getBestAskOrder().orderId == 1);
    assert(book.getBestAskOrder().remainingQuantity == 6);
    assert(book.getBestAskOrder().status == OrderStatus::PARTIALLY_FILLED);
}


// 5. Match multiple price levels
void test_match_multiple_asks() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 3));
    submit(engine, createOrder(2, 102, Outcome::NO, 400, 4));

    submit(engine, createOrder(3, 103, Outcome::YES, 650, 7));

    const auto& trades = engine.getTrades();

    assert(trades.size() == 2);

    assert(trades[0].sellOrderId == 1);
    assert(trades[0].executionPrice == 500);
    assert(trades[0].quantity == 3);

    assert(trades[1].sellOrderId == 2);
    assert(trades[1].executionPrice == 600);
    assert(trades[1].quantity == 4);
}


// 6. Price priority
void test_price_priority() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 600, 5));
    submit(engine, createOrder(2, 102, Outcome::NO, 500, 5));

    submit(engine, createOrder(3, 103, Outcome::YES, 500, 5));

    const auto& trades = engine.getTrades();

    assert(trades.size() == 1);
    assert(trades[0].sellOrderId == 1);
    assert(trades[0].executionPrice == 400);
}


// 7. FIFO priority at same price
void test_fifo_priority() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 2));
    submit(engine, createOrder(2, 102, Outcome::NO, 500, 5));

    submit(engine, createOrder(3, 103, Outcome::YES, 500, 3));

    const auto& trades = engine.getTrades();
    const auto& book = engine.getOrderBook();

    assert(trades.size() == 2);

    assert(trades[0].sellOrderId == 1);
    assert(trades[0].quantity == 2);

    assert(trades[1].sellOrderId == 2);
    assert(trades[1].quantity == 1);

    assert(book.getBestAskOrder().orderId == 2);
    assert(book.getBestAskOrder().remainingQuantity == 4);
}


// 8. Non-crossing orders
void test_non_crossing_buy() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::NO, 500, 10));

    // BUY YES at ₹4.50 cannot match SELL YES at ₹5
    submit(engine, createOrder(2, 102, Outcome::YES, 450, 10));

    assert(engine.getTrades().empty());

    const auto& book = engine.getOrderBook();

    assert(book.getBestBid().value() == 450);
    assert(book.getBestAsk().value() == 500);
}


// 9. BUY NO matches BUY YES
void test_sell_matches_buy() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 700, 10));

    // BUY NO at ₹3 -> SELL YES at ₹7
    submit(engine, createOrder(2, 102, Outcome::NO, 300, 10));

    const auto& trades = engine.getTrades();

    assert(trades.size() == 1);
    assert(trades[0].buyOrderId == 1);
    assert(trades[0].sellOrderId == 2);
    assert(trades[0].executionPrice == 700);
    assert(trades[0].quantity == 10);
}


// 10. Resting BUY price determines execution price
void test_sell_resting_price() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 700, 10));

    // BUY NO at ₹4 -> SELL YES at ₹6
    submit(engine, createOrder(2, 102, Outcome::NO, 400, 10));

    const auto& trades = engine.getTrades();

    assert(trades.size() == 1);
    assert(trades[0].executionPrice == 700);
}


// 11. Reject zero price
void test_invalid_zero_price() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 0, 10));

    assert(engine.getTrades().empty());
    assert(!engine.getOrderBook().getBestBid().has_value());
}


// 12. Reject price equal to payoff
void test_invalid_payoff_price() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, CONTRACT_PAYOFF, 10));

    assert(engine.getTrades().empty());
    assert(!engine.getOrderBook().getBestBid().has_value());
}


// 13. Reject invalid tick size
void test_invalid_tick_size() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 525, 10));

    assert(engine.getTrades().empty());
    assert(!engine.getOrderBook().getBestBid().has_value());
}


// 14. Reject zero quantity
void test_invalid_zero_quantity() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, 0));

    assert(engine.getTrades().empty());
    assert(!engine.getOrderBook().getBestBid().has_value());
}


// 15. Reject negative quantity
void test_invalid_negative_quantity() {
    MatchingEngine engine;

    submit(engine, createOrder(1, 101, Outcome::YES, 500, -5));

    assert(engine.getTrades().empty());
    assert(!engine.getOrderBook().getBestBid().has_value());
}


// 16. Trade stores order IDs, not user IDs
void test_trade_uses_order_ids() {
    MatchingEngine engine;

    submit(engine, createOrder(1001, 101, Outcome::NO, 500, 5));
    submit(engine, createOrder(2002, 102, Outcome::YES, 500, 5));

    const auto& trades = engine.getTrades();

    assert(trades.size() == 1);
    assert(trades[0].buyOrderId == 2002);
    assert(trades[0].sellOrderId == 1001);
}


// Run all tests
int main() {
    test_complete_match();
    test_resting_order_price();
    test_partial_fill_incoming_buy();
    test_partial_fill_resting_sell();
    test_match_multiple_asks();
    test_price_priority();
    test_fifo_priority();
    test_non_crossing_buy();
    test_sell_matches_buy();
    test_sell_resting_price();
    test_invalid_zero_price();
    test_invalid_payoff_price();
    test_invalid_tick_size();
    test_invalid_zero_quantity();
    test_invalid_negative_quantity();
    test_trade_uses_order_ids();

    std::cout << "\nAll 16 MatchingEngine tests passed!\n";

    return 0;
}
