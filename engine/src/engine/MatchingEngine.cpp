#include "engine/MatchingEngine.hpp"
#include "core/Order.hpp"
#include "core/MarketConfig.hpp"
#include "core/Trade.hpp"

#include <type_traits>
#include <variant>
#include <utility>
#include <exception>
#include <string>

namespace orderflow {


    MatchingEngine::MatchingEngine(){
        worker = std::thread(&MatchingEngine::run ,this);
    }


    MatchingEngine::~MatchingEngine() {
    commandQueue.shutdown();

    if (worker.joinable()) {
        worker.join();
    }
}

    CommandResult MatchingEngine::process(Command command) {

    std::unique_lock<std::shared_mutex> lock(stateMutex);

    return std::visit([this](auto&& cmd) -> CommandResult {

        using T = std::decay_t<decltype(cmd)>;

        if constexpr (std::is_same_v<T, SubmitOrder>) {

           return submitOrder(cmd);

        }
        else if constexpr (std::is_same_v<T, CancelOrder>) {

           return cancelOrder(cmd);

        }

    }, command.data);

}

CommandResult MatchingEngine::submitOrder(const SubmitOrder& command) {
    
    if (orderRegistry.find(command.order.orderId) != orderRegistry.end()){

         return{false, command.order.orderId, "Duplicate order ID"};

    }

    

    if (command.order.price <= 0 || command.order.price >= CONTRACT_PAYOFF){

     return {false, command.order.orderId, "Invalid price"};
    }
    if(command.order.price % TICK_SIZE!=0) {

        return {false, command.order.orderId, "Price does not match tick size"};

    }

    if (command.order.originalQuantity <= 0) { 
        return {false, command.order.orderId, "Original quantity must be positive"};
    }

    if (command.order.remainingQuantity != command.order.originalQuantity){ 
        return{false, command.order.orderId, "Remaining quantity must equal original quantity"};
    }

    if (command.order.outcome != Outcome::YES &&
    command.order.outcome != Outcome::NO) {
        return{false, command.order.orderId, "Invalid Order"};
    }

    auto [it, inserted] = orderRegistry.emplace(
    command.order.orderId, command.order
    );


    if (it->second.outcome == Outcome::YES) {
        // BUY YES -> BUY YES
        it->second.canonicalSide = Side::BUY;
        it->second.canonicalPrice = it->second.price;
    }
    else if (it->second.outcome == Outcome::NO) {
        // BUY NO -> SELL YES
        it->second.canonicalSide = Side::SELL;
        it->second.canonicalPrice = CONTRACT_PAYOFF - it->second.price;
    }

    // Next: pass normalized order to Matching Engine MatchOrder function
    // orderbook.addOrder(order);
    matchOrders(it->second);

    // Determine final status
    if (it->second.remainingQuantity == 0) {
        it->second.status = OrderStatus::FILLED;
    }
    else if (it->second.remainingQuantity < it->second.originalQuantity) {
        it->second.status = OrderStatus::PARTIALLY_FILLED;
    }
    else {
        it->second.status = OrderStatus::OPEN;
    }

    // Add remaining quantity to OrderBook
    if (it->second.remainingQuantity > 0) {
        orderbook.addOrder(it->second);
    }
    return {true, command.order.orderId, "Order accepted"};
}

CommandResult MatchingEngine::cancelOrder(const CancelOrder& command) {
    // find the order exists?
    auto order = orderRegistry.find(command.orderId);

    if(order==orderRegistry.end()){
        return {false, command.orderId, "No order exist with Order ID .."};
    }

    if(order->second.status == OrderStatus::CANCELLED || 
       order->second.status== OrderStatus::FILLED){
        return {false, command.orderId, "Order cannot be cancelled"};
       }
    
    bool cancelled = orderbook.cancelOrder(order->second.orderId);

    if(cancelled){
        order->second.status=OrderStatus::CANCELLED;
        return {true, command.orderId, "Cancelled successfully"};
    }
    return {false, command.orderId, "Order not found in active order book"};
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

// std:: Order MatchingEngine::getOrderById(uint64_t orderId) const {
    
//    auto found = orderRegistry.find(orderId);

//      if (found == orderRegistry.end()) {
//       return nullptr;
//    }else {
//     return &found->second;
//    }
// }


void MatchingEngine::run() {

    QueuedCommand cmd;

    while (commandQueue.pop(cmd)) {

        try {
            CommandResult result = process(cmd.command);

            cmd.completion.set_value(result);
        }
        catch (const std::exception& e) {

            uint64_t orderId = std::visit(
                [](const auto& command) -> uint64_t {

                    using T = std::decay_t<decltype(command)>;

                    if constexpr (std::is_same_v<T, SubmitOrder>) {
                        return command.order.orderId;
                    }
                    else {
                        return command.orderId;
                    }

                },
                cmd.command.data
            );

            cmd.completion.set_value({
                false,
                orderId,
                std::string("Command processing failed: ") + e.what()
            });
        }
    }
}

std::future<CommandResult> MatchingEngine::enqueue(Command cmd){
    
    QueuedCommand queuedCommand;
    queuedCommand.command = std::move(cmd);

    std::future<CommandResult> result =
        queuedCommand.completion.get_future();

    if (!commandQueue.push(std::move(queuedCommand))) {
        return std::async(std::launch::deferred, [] {
            return CommandResult{false, 0, "Command queue is shut down"};
        });
    }

    return result;
}

std::vector<Trade> MatchingEngine::getTrades() const {
    std::shared_lock<std::shared_mutex> lock(stateMutex);
    return trades;
}


std::optional<Order> MatchingEngine::getOrderById(uint64_t orderId) const {
    std::shared_lock<std::shared_mutex> lock(stateMutex);

    auto it = orderRegistry.find(orderId);

    if (it == orderRegistry.end()) {
        return std::nullopt;
    }

    return it->second;
}


OrderBookSnapshot MatchingEngine::getOrderBook() const {
    std::shared_lock<std::shared_mutex> lock(stateMutex);
    return orderbook.createSnapshot();
}

} // namespace orderflow