
#include "engine/MatchingEngine.hpp"
#include "core/Command.hpp"
#include "core/Order.hpp"

#include <iostream>
#include <vector>
#include <chrono>
#include <algorithm>
#include <numeric>
#include <cstdint>
#include <cmath>
#include <iomanip>

using namespace orderflow;
using namespace std::chrono;

constexpr uint64_t WARMUP_PAIR_COUNT = 5000;
constexpr uint64_t PAIR_COUNT = 20000;

Order createBenchmarkOrder(
    uint64_t orderId,
    Outcome outcome
) {
    Order order{};

    order.orderId = orderId;
    order.userId = orderId + 1000;
    order.marketId = 1;
    order.outcome = outcome;
    order.price = 500;
    order.originalQuantity = 1;
    order.remainingQuantity = 1;
    order.sequenceNumber = orderId;
    order.status = OrderStatus::OPEN;

    return order;
}

// Nearest-rank percentile.
// Input vector must already be sorted.
double percentile(
    const std::vector<double>& sortedLatencies,
    double percent
) {
    if (sortedLatencies.empty()) {
        return 0.0;
    }

    size_t index = static_cast<size_t>(
        std::ceil((percent / 100.0) * sortedLatencies.size())
    ) - 1;

    return sortedLatencies[index];
}

// Run warm-up using a separate MatchingEngine.
// These operations are not included in benchmark measurements.
bool runWarmup() {

    MatchingEngine warmupEngine;

    for (uint64_t i = 0; i < WARMUP_PAIR_COUNT; ++i) {

        uint64_t sellId = (i * 2) + 1;
        uint64_t buyId = (i * 2) + 2;

        Order sellOrder = createBenchmarkOrder(
            sellId, Outcome::NO
        );

        Order buyOrder = createBenchmarkOrder(
            buyId, Outcome::YES
        );

        CommandResult sellResult = warmupEngine.process(
            Command{SubmitOrder{sellOrder}}
        );

        if (!sellResult.success) {
            std::cerr << "Warm-up sell order failed: "
                      << sellResult.message << '\n';
            return false;
        }

        CommandResult buyResult = warmupEngine.process(
            Command{SubmitOrder{buyOrder}}
        );

        if (!buyResult.success) {
            std::cerr << "Warm-up buy order failed: "
                      << buyResult.message << '\n';
            return false;
        }
    }

    auto trades = warmupEngine.getTrades();

    if (trades.size() != WARMUP_PAIR_COUNT) {
        std::cerr << "Warm-up trade count mismatch!\n";
        return false;
    }

    return true;
}

int main() {

    std::cout << "Starting warm-up phase...\n";

    if (!runWarmup()) {
        std::cerr << "Warm-up failed. Benchmark aborted.\n";
        return 1;
    }

    std::cout << "Warm-up completed successfully.\n";

    // Fresh engine: no warm-up orders or trades.
    MatchingEngine engine;

    std::vector<double> latencies;
    latencies.reserve(PAIR_COUNT * 2);

    auto benchmarkStart = steady_clock::now();

    for (uint64_t i = 0; i < PAIR_COUNT; ++i) {

        uint64_t sellId = (i * 2) + 1;
        uint64_t buyId = (i * 2) + 2;

        Order sellOrder = createBenchmarkOrder(
            sellId, Outcome::NO
        );

        Order buyOrder = createBenchmarkOrder(
            buyId, Outcome::YES
        );

        // Measure first order.
        auto start1 = steady_clock::now();

        CommandResult sellResult = engine.process(
            Command{SubmitOrder{sellOrder}}
        );

        auto end1 = steady_clock::now();

        if (!sellResult.success) {
            std::cerr << "Sell order failed: "
                      << sellResult.message << '\n';
            return 1;
        }

        latencies.push_back(
            duration<double, std::micro>(
                end1 - start1
            ).count()
        );

        // Measure second order.
        auto start2 = steady_clock::now();

        CommandResult buyResult = engine.process(
            Command{SubmitOrder{buyOrder}}
        );

        auto end2 = steady_clock::now();

        if (!buyResult.success) {
            std::cerr << "Buy order failed: "
                      << buyResult.message << '\n';
            return 1;
        }

        latencies.push_back(
            duration<double, std::micro>(
                end2 - start2
            ).count()
        );
    }

    auto benchmarkEnd = steady_clock::now();

    double totalSeconds =
        duration<double>(
            benchmarkEnd - benchmarkStart
        ).count();

    const uint64_t totalOrders = PAIR_COUNT * 2;

    double averageLatency =
        std::accumulate(
            latencies.begin(),
            latencies.end(),
            0.0
        ) / latencies.size();

    // Sort once, then calculate percentiles.
    std::sort(latencies.begin(), latencies.end());

    double p95 = percentile(latencies, 95);
    double p99 = percentile(latencies, 99);

    double throughput =
        static_cast<double>(totalOrders) / totalSeconds;

    auto trades = engine.getTrades();

    std::cout << std::fixed << std::setprecision(3);

    std::cout << "\n========== ORDERFLOW MATCHING ENGINE BENCHMARK ==========\n";

    std::cout << "Warm-up orders: "
              << WARMUP_PAIR_COUNT * 2 << '\n';

    std::cout << "Measured orders: "
              << totalOrders << '\n';

    std::cout << "Expected trades: "
              << PAIR_COUNT << '\n';

    std::cout << "Actual trades: "
              << trades.size() << '\n';

    std::cout << "\nPerformance:\n";

    std::cout << "Total time: "
              << totalSeconds * 1000 << " ms\n";

    std::cout << "Throughput: "
              << throughput << " orders/sec\n";

    std::cout << "Average latency: "
              << averageLatency << " us\n";

    std::cout << "P95 latency: "
              << p95 << " us\n";

    std::cout << "P99 latency: "
              << p99 << " us\n";

    std::cout << "=========================================================\n";

    if (trades.size() != PAIR_COUNT) {
        std::cerr << "ERROR: Trade count mismatch!\n";
        return 1;
    }

    std::cout << "Benchmark completed successfully.\n";

    return 0;
}
