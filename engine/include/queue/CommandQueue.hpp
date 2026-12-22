
#pragma once

#include "core/Command.hpp"

#include <queue>
#include <mutex>
#include <condition_variable>

namespace orderflow {

class CommandQueue {
private:
    std::queue<Command> commands;

    std::mutex mutex;
    std::condition_variable cv;
    bool stopped = false;

public:
    void push(Command command);
    bool pop(Command& command);
    void shutdown();

};

} // namespace orderflow
