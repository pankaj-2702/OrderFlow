
#include <gtest/gtest.h>

#include "queue/CommandQueue.hpp"

#include <future>
#include <chrono>

using namespace orderflow;

namespace {

QueuedCommand makeQueuedCommand(uint64_t orderId) {
    QueuedCommand queued;
    queued.command = Command{CancelOrder{orderId}};
    return queued;
}

}

TEST(CommandQueueTest, PushAndPop) {
    CommandQueue queue;

    auto input = makeQueuedCommand(101);

    ASSERT_TRUE(queue.push(std::move(input)));

    QueuedCommand output;
    ASSERT_TRUE(queue.pop(output));

    auto& cancel = std::get<CancelOrder>(output.command.data);
    EXPECT_EQ(cancel.orderId, 101);
}

TEST(CommandQueueTest, FIFOOrder) {
    CommandQueue queue;

    ASSERT_TRUE(queue.push(makeQueuedCommand(101)));
    ASSERT_TRUE(queue.push(makeQueuedCommand(102)));
    ASSERT_TRUE(queue.push(makeQueuedCommand(103)));

    QueuedCommand output;

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.command.data).orderId, 101);

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.command.data).orderId, 102);

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.command.data).orderId, 103);
}

TEST(CommandQueueTest, ShutdownDrainsPendingCommands) {
    CommandQueue queue;

    ASSERT_TRUE(queue.push(makeQueuedCommand(101)));
    ASSERT_TRUE(queue.push(makeQueuedCommand(102)));

    queue.shutdown();

    QueuedCommand output;

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.command.data).orderId, 101);

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.command.data).orderId, 102);

    EXPECT_FALSE(queue.pop(output));
}

TEST(CommandQueueTest, RejectPushAfterShutdown) {
    CommandQueue queue;

    queue.shutdown();

    EXPECT_FALSE(queue.push(makeQueuedCommand(101)));
}

TEST(CommandQueueTest, ShutdownWakesWaitingConsumer) {
    CommandQueue queue;

    auto result = std::async(std::launch::async, [&queue]() {
        QueuedCommand output;
        return queue.pop(output);
    });

    EXPECT_EQ(
        result.wait_for(std::chrono::milliseconds(100)),
        std::future_status::timeout
    );

    queue.shutdown();

    EXPECT_FALSE(result.get());
}

TEST(CommandQueueTest, ShutdownCanBeCalledMultipleTimes) {
    CommandQueue queue;

    ASSERT_TRUE(queue.push(makeQueuedCommand(101)));

    queue.shutdown();
    queue.shutdown();

    QueuedCommand output;

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.command.data).orderId, 101);

    EXPECT_FALSE(queue.pop(output));
}
