
#pragma once

#include "core/Command.hpp"
#include "core/QueuedCommand.hpp"

#include <queue>
#include <mutex>
#include <condition_variable>

namespace orderflow {

class CommandQueue {
private:
    std::queue<QueuedCommand> commands;

    std::mutex mutex;
    std::condition_variable cv;
    bool stopped = false;

public:
    bool push(QueuedCommand command);
    bool pop(QueuedCommand& command);
    void shutdown();

};

} // namespace orderflow
