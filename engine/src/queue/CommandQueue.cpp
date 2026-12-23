
#include "queue/CommandQueue.hpp"

#include <utility>

namespace orderflow {

bool CommandQueue::push(QueuedCommand command) {

    {
        std::lock_guard<std::mutex> lock(mutex);


        //For shutdown don't take more commands into Queue
        if(stopped) return false;

        commands.push(std::move(command));
    }

    cv.notify_one();

    return true;
}

bool CommandQueue::pop(QueuedCommand& command) {

    std::unique_lock<std::mutex> lock(mutex);

    cv.wait(lock, [this] {
        return stopped || !commands.empty();
    });

    if(stopped && commands.empty()) return false;

    command = std::move(commands.front());

    commands.pop();

    return true;
}


void CommandQueue::shutdown(){
    {
    std::lock_guard<std::mutex> lock(mutex);
    stopped=true;
    }
    cv.notify_all();
}

} // namespace orderflow
