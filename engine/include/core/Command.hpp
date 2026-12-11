
#pragma once

#include "models/SubmitOrder.hpp"
#include "models/CancelOrder.hpp"

#include <variant>

namespace orderflow {

using CommandData = std::variant<SubmitOrder, CancelOrder>;

struct Command {
    CommandData data;
};

} // namespace orderflow
