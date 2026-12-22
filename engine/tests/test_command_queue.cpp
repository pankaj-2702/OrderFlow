
#include <gtest/gtest.h>

#include "queue/CommandQueue.hpp"

#include <thread>
#include <future>
#include <chrono>

using namespace orderflow;

// Test 1: A pushed command can be retrieved.
TEST(CommandQueueTest, PushAndPop) {
    CommandQueue queue;

    Command input{CancelOrder{101}};
    queue.push(input);

    Command output;
    ASSERT_TRUE(queue.pop(output));

    EXPECT_EQ(std::get<CancelOrder>(output.data).orderId, 101);
}

// Test 2: Commands are retrieved in FIFO order.
TEST(CommandQueueTest, FIFOOrder) {
    CommandQueue queue;

    queue.push(Command{CancelOrder{101}});
    queue.push(Command{CancelOrder{102}});
    queue.push(Command{CancelOrder{103}});

    Command output;

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.data).orderId, 101);

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.data).orderId, 102);

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.data).orderId, 103);
}

// Test 3: Shutdown drains commands already in the queue.
TEST(CommandQueueTest, ShutdownDrainsPendingCommands) {
    CommandQueue queue;

    queue.push(Command{CancelOrder{101}});
    queue.push(Command{CancelOrder{102}});

    queue.shutdown();

    Command output;

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.data).orderId, 101);

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.data).orderId, 102);

    EXPECT_FALSE(queue.pop(output));
}

// Test 4: Commands pushed after shutdown are rejected.
TEST(CommandQueueTest, RejectPushAfterShutdown) {
    CommandQueue queue;

    queue.shutdown();

    queue.push(Command{CancelOrder{101}});

    Command output;
    EXPECT_FALSE(queue.pop(output));
}

// Test 5: A waiting consumer wakes up when shutdown occurs.
TEST(CommandQueueTest, ShutdownWakesWaitingConsumer) {
    CommandQueue queue;

    auto result = std::async(std::launch::async, [&queue]() {
        Command output;
        return queue.pop(output);
    });

    // The consumer should remain blocked while the queue is empty.
    EXPECT_EQ(
        result.wait_for(std::chrono::milliseconds(100)),
        std::future_status::timeout
    );

    queue.shutdown();

    EXPECT_FALSE(result.get());
}

// Test 6: Calling shutdown multiple times is safe.
TEST(CommandQueueTest, ShutdownCanBeCalledMultipleTimes) {
    CommandQueue queue;

    queue.push(Command{CancelOrder{101}});

    queue.shutdown();
    queue.shutdown();

    Command output;

    ASSERT_TRUE(queue.pop(output));
    EXPECT_EQ(std::get<CancelOrder>(output.data).orderId, 101);

    EXPECT_FALSE(queue.pop(output));
}
