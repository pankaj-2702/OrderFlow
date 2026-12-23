#pragma once

#include <cstdint>
#include <string>

namespace orderflow {

struct CommandResult {
    bool success;
    uint64_t orderId;
    std::string message;
};

} // namespace orderflow