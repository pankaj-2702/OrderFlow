#pragma once

#include "core/Command.hpp"
#include "core/CommandResult.hpp"

#include <future>

namespace orderflow {

struct QueuedCommand {
    Command command;
    std::promise<CommandResult> completion;
};

} // namespace orderflow