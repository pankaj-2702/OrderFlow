#include "engine/MatchingEngine.hpp"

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
    // Order submission logic will go here.
}

void MatchingEngine::cancelOrder(const CancelOrder& command) {
    // Order cancellation logic will go here.
}

} // namespace orderflow