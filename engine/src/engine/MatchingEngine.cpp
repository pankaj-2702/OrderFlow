#include "engine/MatchingEngine.hpp"
#include "engine/include/core/Order.hpp"
#include "engine/include/core/MarketConfig.hpp"

#include <type_traits>
#include <variant>


namespace orderflow {

void MatchingEngine::process(Command command) {

    std::visit([this](auto&& cmd) {

        using T = std::decay_t<decltype(cmd)>;

        if constexpr (std::is_same_v<T, SubmitOrder>) {

            submitOrder(cmd);

        }
        else if constexpr (std::is_same_v<T, CancelOrder>) {

            cancelOrder(cmd);

        }

    }, command.data);

}

void MatchingEngine::submitOrder(const SubmitOrder& command) {
    Order order = command.order;

    if (order.price <= 0 || order.price >= CONTRACT_PAYOFF) return;
    if(order.price % TICK_SIZE!=0) return;


    if (order.outcome == Outcome::YES) {
        // BUY YES -> BUY YES
        order.canonicalSide = Side::BUY;
        order.canonicalPrice = order.price;
    }
    else if (order.outcome == Outcome::NO) {
        // BUY NO -> SELL YES
        order.canonicalSide = Side::SELL;
        order.canonicalPrice = CONTRACT_PAYOFF - order.price;
    }

    // Next: pass normalized order to OrderBook
    orderbook.addOrder(order);
}

void MatchingEngine::cancelOrder(const CancelOrder& command) {
    // Order cancellation logic will go here.
}

} // namespace orderflow