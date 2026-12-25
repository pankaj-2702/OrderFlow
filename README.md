# OrderFlow

**A C++20-based simulated binary prediction-market matching engine.**

OrderFlow is a project focused on designing and implementing the core matching infrastructure behind a binary prediction market. It uses a price-time priority order book to match YES and NO orders through a canonical YES order book.

> **Project status: In Development**

The matching engine and its initial testing and benchmarking infrastructure are implemented. The command queue and broader application architecture are being developed incrementally.

---

## Table of Contents

- [Project Overview](#project-overview)
- [Core Concepts](#core-concepts)
- [Architecture](#architecture)
- [Technology Stack](#technology-stack)
- [Current Features](#current-features)
- [Project Structure](#project-structure)
- [Getting Started](#getting-started)
- [Testing](#testing)
- [Performance Benchmark](#performance-benchmark)
- [Development Roadmap](#development-roadmap)
- [Disclaimer](#disclaimer)

## Project Overview

OrderFlow simulates a binary prediction market where users can place orders on two possible outcomes:

- **YES** — the event occurs.
- **NO** — the event does not occur.

Each contract has a fixed payout of ₹10:

- Winning contract: ₹10
- Losing contract: ₹0

The platform uses virtual balances and simulated transactions. It does not support real-money deposits or withdrawals.

The primary engineering focus is building a reliable matching engine that can efficiently process orders, maintain an order book, execute trades, and preserve price-time priority.

## Core Concepts

### 1. Canonical YES Order Book

OrderFlow maintains one canonical YES order book.

Internally, BUY NO orders are normalized into SELL YES orders:

\[
BUY\ NO(q) \rightarrow SELL\ YES(10-q)
\]

This allows both outcomes to be matched using a single order book.

### 2. Price-Time Priority

Orders are matched using price-time priority:

- Higher-priced BUY orders receive priority.
- Lower-priced SELL orders receive priority.
- Orders at the same price are processed FIFO (First In, First Out).

### 3. Order Matching

A match occurs when:

\[
BestBid \geq BestAsk
\]

The execution quantity is:

\[
Q_{trade} = \min(Q_{buy}, Q_{sell})
\]

The resting order's price determines the execution price.

### 4. Price Representation

Prices are stored as integer paise rather than floating-point values.

| Parameter | Value |
|---|---:|
| Contract payout | 1000 paise (₹10) |
| Minimum tick size | 50 paise (₹0.50) |
| Price representation | Integer |

This avoids floating-point precision issues in financial calculations.

## Architecture

The planned architecture separates order processing, matching, and application-level responsibilities.

```text
                 Incoming Orders
                        |
                        v
                 Command Interface
                        |
                        v
                  Command Queue
                        |
                        v
                Matching Engine
                        |
                        v
                    OrderBook
                        |
                        v
                  Trade Execution
```

The matching engine is designed around a single authoritative writer for each order book.

This provides deterministic order-book mutation while allowing concurrency around command submission and read operations.

The command queue and worker-thread integration are part of the ongoing development roadmap.

## Technology Stack

| Technology | Purpose |
|---|---|
| C++20 | Core matching engine |
| CMake | Build system |
| STL | Data structures and synchronization |
| GoogleTest | Unit and integration testing |
| ThreadSanitizer | Data-race detection |
| Git & GitHub | Version control |

**Planned application technologies:**

- Node.js and Express — backend API
- PostgreSQL — persistent storage
- React and TypeScript — frontend
- WebSockets — real-time updates

These application components are planned and should not be considered implemented yet.

## Current Features

- [x] YES/NO binary contract model
- [x] Canonical YES order book
- [x] BUY NO order normalization
- [x] Price-time priority
- [x] FIFO order matching
- [x] Partial order execution
- [x] Trade generation
- [x] Order lifecycle management
- [x] Order cancellation
- [x] Integer-based price representation
- [x] Order book snapshots
- [x] Thread-safe state access
- [x] GoogleTest test suite
- [x] ThreadSanitizer testing
- [x] Initial matching-engine benchmark
- [ ] Complete command queue and worker-thread integration
- [ ] Command queue performance benchmark
- [ ] Concurrency performance benchmark
- [ ] Backend API
- [ ] Database integration
- [ ] Frontend
- [ ] End-to-end testing

## Project Structure

```text
OrderFlow/
│
├── engine/
│   ├── include/
│   │   ├── book/
│   │   ├── core/
│   │   ├── engine/
│   │   ├── models/
│   │   └── queue/
│   │
│   ├── src/
│   │   ├── book/
│   │   ├── engine/
│   │   └── queue/
│   │
│   ├── tests/
│   │   ├── test_orderbook.cpp
│   │   ├── test_matching_engine.cpp
│   │   └── test_command_queue.cpp
│   │
│   └── benchmarks/
│       └── benchmark_matching_engine.cpp
│
├── CMakeLists.txt
└── .gitignore
```

## Getting Started

### Prerequisites

- C++20-compatible compiler
- CMake 3.20 or later
- GoogleTest

### Clone the repository

```bash
git clone https://github.com/pankaj-2702/OrderFlow.git
cd OrderFlow
```

### Build

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release -j
```

### Run tests

```bash
ctest --test-dir build-release --output-on-failure
```

### Run the matching-engine benchmark

```bash
./build-release/benchmark_matching_engine
```

The benchmark includes a warm-up phase followed by the measured workload.

## Testing

The project uses GoogleTest for automated testing.

Current test coverage includes:

- Order book operations
- Price-time priority
- Order matching
- Partial fills
- Order cancellation
- Command queue operations
- Concurrent state access
- Order book snapshot consistency

The current test suite contains **50 tests**, all passing in the latest recorded run.

ThreadSanitizer was also used to test exercised concurrent code paths, with no data-race reports in that run.

Passing tests and sanitizer runs do not guarantee the absence of every possible concurrency issue.

## Performance Benchmark

The initial matching-engine benchmark measures synchronous order processing through `MatchingEngine::process()`.

### Benchmark configuration

| Parameter | Value |
|---|---:|
| Warm-up orders | 10,000 |
| Measured orders | 40,000 |
| Expected trades | 20,000 |
| Benchmark repetitions | 6 |
| Build configuration | Release |
| Compiler | GCC 15.2.1 |
| CPU | Intel Core i5-13500H |

### Preliminary results

Results below are the median across six runs.

| Metric | Result |
|---|---:|
| Throughput | ~2.312 million orders/sec |
| Average latency | 0.376 µs |
| P95 latency | 0.315 µs |
| P99 latency | 2.881 µs |

All six runs successfully generated the expected 20,000 trades from 40,000 measured orders.

**Benchmark limitations:** These figures represent a synthetic workload using the synchronous matching-engine path. They do not measure command queue performance, worker-thread dispatch, the backend API, database operations, or end-to-end application throughput. The throughput measurement also includes order construction and benchmark-loop overhead.

The benchmark is an initial baseline, not a claim of production performance.

## Development Roadmap

OrderFlow is being developed in stages.

| Stage | Focus | Status |
|---|---|---|
| Stage 1 | Core matching engine | In progress / baseline captured |
| Stage 2 | Command queue and worker thread | Planned |
| Stage 3 | Concurrency and safe state access | In progress |
| Stage 4 | Backend and application integration | Planned |
| Stage 5 | Database and persistence | Planned |
| Stage 6 | Frontend and real-time updates | Planned |

Each major stage will include automated testing and a dedicated performance benchmark.

## Disclaimer

OrderFlow is an educational software engineering project built around simulated prediction markets.

It uses virtual balances and does not facilitate real-money trading, deposits, or withdrawals.

---

**Built as an exploration of C++ systems programming, order-book design, concurrency, and performance engineering.**
