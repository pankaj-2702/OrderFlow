#include "engine/MatchingEngine.hpp"
#include "core/Order.hpp"
#include "core/MarketConfig.hpp"
#include "core/Trade.hpp"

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

    // Next: pass normalized order to Matching Engine MatchOrder function
    // orderbook.addOrder(order);
    matchOrders(order);

    // Determine final status
    if (order.remainingQuantity == 0) {
        order.status = OrderStatus::FILLED;
    }
    else if (order.remainingQuantity < order.originalQuantity) {
        order.status = OrderStatus::PARTIALLY_FILLED;
    }
    else {
        order.status = OrderStatus::OPEN;
    }

    // Add remaining quantity to OrderBook
    if (order.remainingQuantity > 0) {
        orderbook.addOrder(order);
    }
}

void MatchingEngine::cancelOrder(const CancelOrder& command) {
    // Order cancellation logic will go here.
}


void MatchingEngine::matchOrders(Order& order){
  
    //check the side
    if(order.canonicalSide==Side::BUY){

       auto bestAskPrice = orderbook.getBestAsk();

        while(bestAskPrice.has_value() &&
              bestAskPrice.value() <= order.canonicalPrice && 
              order.remainingQuantity>0){

             Order& bestAsk = orderbook.getBestAskOrder();
             int tradedQuantity = std::min(
                bestAsk.remainingQuantity,
                order.remainingQuantity);
             

                // Update the quantity
             bestAsk.remainingQuantity-=tradedQuantity;
             order.remainingQuantity-=tradedQuantity;


              //Execution Price
              int executionPrice = bestAsk.canonicalPrice;
               
              //Create A Trade
              Trade trade;
              trade.buyOrderId=order.orderId;
              trade.sellOrderId=bestAsk.orderId;
              trade.executionPrice=executionPrice;
              trade.quantity=tradedQuantity;

              trades.push_back(trade);

             if(bestAsk.remainingQuantity==0){

                bestAsk.status=OrderStatus::FILLED;
                orderbook.removeBestAskOrder();
                
             }else{

                bestAsk.status=OrderStatus::PARTIALLY_FILLED;

             }

             bestAskPrice = orderbook.getBestAsk();
        }

    }else if(order.canonicalSide==Side::SELL){
        
        auto bestBidPrice = orderbook.getBestBid();

        while(bestBidPrice.has_value() &&
              bestBidPrice.value() >= order.canonicalPrice && 
              order.remainingQuantity>0){

             Order& bestBid = orderbook.getBestBidOrder();
             int tradedQuantity = std::min(
                bestBid.remainingQuantity,
                order.remainingQuantity);

             bestBid.remainingQuantity-=tradedQuantity;
             order.remainingQuantity-=tradedQuantity;

             
             int executionPrice = bestBid.canonicalPrice;

              //Create A Trade
              Trade trade;
              trade.buyOrderId=bestBid.orderId;
              trade.sellOrderId=order.orderId;
              trade.executionPrice=executionPrice;
              trade.quantity=tradedQuantity;
              
              trades.push_back(trade);

             if(bestBid.remainingQuantity==0){

                bestBid.status=OrderStatus::FILLED;
                orderbook.removeBestBidOrder();
             }else{

                bestBid.status=OrderStatus::PARTIALLY_FILLED;
                
             }

             bestBidPrice = orderbook.getBestBid();
        }

    }
}
} // namespace orderflow