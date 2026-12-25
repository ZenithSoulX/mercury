# Mercury

**A price-time-priority limit order book and LOBSTER replay engine in C++20, profiled and benchmarked on real NASDAQ order flow.**

Mercury is a C++20 limit order book matching engine designed for deterministic replay, correctness verification, and empirical latency measurement on historical NASDAQ TotalView-ITCH order flow (via LOBSTER datasets). Instead of relying solely on synthetic unit cases, it replays real event streams, checks reconstructed book states against LOBSTER reference snapshots, and pairs a zero-copy `mmap` parser with intrusive order lists, slab memory pooling, and flat lookups.

## System Architecture

Mercury is organized as a strict layered hierarchy so each layer only knows its immediate downstream contract:

```mermaid
flowchart TD
    subgraph IO["LOBSTER Input Files"]
        MSG["message.csv"]
        OBCSV["orderbook.csv"]
    end

    subgraph Parsers["Zero-Copy & Snapshot Parsers"]
        LP["LobsterParser<br/>(mmap + memchr)"]
        LBP["LobsterOrderbookParser<br/>(reference snapshots)"]
    end

    subgraph Replay["Replay & Verification"]
        RE["ReplayEngine<br/>seq nums · dispatch · latency"]
        BV["BookValidator<br/>snapshot parity"]
    end

    subgraph Engine["OrderBook Core"]
        OB["OrderBook<br/>price-time-priority matching"]
        FM["FlatOrderMap<br/>OrderID -> Order*"]
        POOL["Slab / Pool Allocator<br/>order lifetime"]
        TRD["std::vector&lt;Trade&gt;"]

        BID["BookSide (bids)<br/>PriceIndex"]
        ASK["BookSide (asks)<br/>PriceIndex"]
    end

    LVL["PriceLevel<br/>metadata · FIFO head/tail"]
    ORD["Order<br/>intrusive prev / next / level"]

    MSG --> LP
    OBCSV --> LBP
    LP --> RE
    LBP -.-> BV
    RE -->|submit / cancel / reduce| OB
    OB --> BV
    OB --> FM
    OB --> TRD
    RE -.-> POOL
    OB --> BID
    OB --> ASK
    BID --> LVL
    ASK --> LVL
    LVL <--> ORD
```

## Performance Snapshot (Apple Silicon)

*Measured in Release mode (`-O3 -DNDEBUG`, sanitizers off) across 5 runs after discarding 1 warm-up run.*

### Replay Throughput

| Dataset | Events | Median Throughput | Range (Min–Max) |
|---------|--------|-------------------|----------|
| AAPL 2012 L1 | 118,497 | 10.55 M events/sec | 7.70–12.05 M events/sec |
| AAPL 2012 L5 | 301,587 | 11.67 M events/sec | 10.30–11.70 M events/sec |

**Observation:** L5 sustains higher median throughput than L1 despite processing ~2.5× as many events. Its workload is heavier on cancellations/reductions relative to matching volume (35,243 trades on 118,497 L1 events vs. 43,754 trades on 301,587 L5 events), and L5 also hits steady cache/branch warmth more consistently after run 1.

### AAPL 2012 L1 dataset

| Operation | p50 | p90 | p99 | p99.9 |
|-----------|-----|-----|-----|-------|
| Submit | 83 ns | 334 ns | 833 ns | 1583 ns |
| Cancel | 42 ns | 250 ns | 667 ns | 1250 ns | 
| Reduce | 42 ns | 83 ns | 542 ns | N/A (<3k ops) |

### AAPL 2012 L5 dataset

| Operation | p50 | p90 | p99 | p99.9 |
|-----------|-----|-----|-----|-------|
| Submit | 42 ns | 250 ns | 416 ns | 750 ns |
| Cancel | 42 ns | 125 ns | 291 ns | 333 ns |
| Reduce | 41 ns | 42 ns | 84 ns | N/A (<3k ops) | 

**Note:** `max` latency is still reported by `latency_report`, but it is intentionally omitted from the performance snapshot because single-event outliers are highly sensitive to OS scheduling and background noise. Percentile-based metrics (`p50`, `p90`, `p99`, and `p99.9`) give a more representative view of the engine's latency characteristics, and sub-100 ns steps reflect Apple Silicon `steady_clock` tick quantization (~41.67 ns).

*(Benchmarks were collected using `./build_release/latency_report` on Release builds against historical LOBSTER order flow.)*

### Benchmark Environment

| Component | Value |
|------------|---------|
| Machine | Apple MacBook Air (M4) |
| Memory | 16 GB |
| OS | macOS 26.6.2 |
| Architecture | arm64 |
| Compiler | Apple Clang 21 |
| Build | Release (`-O3 -DNDEBUG`, sanitizers off) |

## Testing & Verification 

Mercury is verified using:

- **GoogleTest** unit tests covering order book matching, `mmap`-backed LOBSTER parsing (including missing files, bounds, and line endings), and a replay logic.
- **AddressSanitizer (ASan)** and **UndefinedBehaviorSanitizer (UBSan)** builds for memory-safety and undefined-behavior detection.
- End-to-end replay parity checks on representative L1/L5 datasets.

## Build & Run

### Prerequisites 
- C++20 compatible compiler
- CMake 
- Git

### Run Tests 
To run the test suite:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DMERCURY_ENABLE_SANITIZERS=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

### Run Latency & Throughput Benchmarks
```bash
cmake -S . -B build_release -DCMAKE_BUILD_TYPE=Release -DMERCURY_ENABLE_SANITIZERS=OFF
cmake --build build_release -j
./build_release/latency_report path/to/message.csv
./build_release/benchmark_replay path/to/message.csv
```

## Why This Project

Most limit order book projects stop at correctness against self-written test cases. Mercury goes further in three specific ways:

1. **Replay on real market data:** Mercury processes historical NASDAQ TotalView-ITCH events from the LOBSTER dataset, allowing correctness checks and performance measurements on real order flow rather than synthetic scenarios (see `data/README.md` for validation details).
2. **Measured, not assumed:** Every performance claim in this README is backed by reproducible measurements (`./build_release/latency_report` and `./build_release/benchmark_replay`), not theoretical complexity arguments alone.
3. **Documented with reasoning, not just description:** Non-trivial design trade-offs—such as flat/sorted index structures over `std::map`, distinct numeric types (`Quantity` vs. `Volume`), and deleted copy/move semantics on `Order`—are recorded with their alternatives and resolution rationale in `docs/`.

## Optimization Progression (v0 -> v1.0)

Early versions of Mercury stored resting orders inside each `PriceLevel` using std::list<Order*>. While functionally correct, this design required a separate heap allocation for every list node and introduced additional pointer indirection during matching and cancellation.

The following optimisations were done one after another thus improving the throughput and latency benchmarks :

### 1. Intrusive Price Levels (Replacing std::list<Order*>)
- `std::list<Order*>` allocated a seperate heap node per resting order and added pointer indirection during matching and cancellation. Moving linkage pointers directly to `Order` kept FIFO ordering with O(1) removal while cutting per-node allocation overhead.

### 2. Order Storage & Retirement
- A `std::deque` baseline left stale/retired orders lingering in memory and complicated deterministic reuse. Moving order lifetime behind a slab memory pool (`MemoryPool<Order>`) with a retirement hook bounded allocations churn on the hot path and made order reuse explicit. 

### 3. Order Lookup 
- Pointer/map lookups for `OrderID -> Order*` on cancels and reductions added indirection and cache misses as active order counts grew. Replacing that path with `flat_order_map` improved lookup locality during replay.

### 4. Gated Latency Recording
- Unconditional timing hooks and per-event trade vectors add measurement distortion and heap churn during replay. Gating latency capture and reusing `trade_scratch_` kept steady-state matching allocations off the hot path.

### 5. Zero-copy mmap Parser
- Buffered stream reads, `std::string` copies, and repeated `std::from_chars`/`std::string_view::find` scans dominated wall time. Switching `LobsterParser` to read-only `mmap` with `memchr` line slicing eliminated I/O copying and shifted remaining parser cost into delimiter scanning and field parsing.

### Trade-offs & Scope Notes 
- Slab pooling, intrusive lists, and `flat_order_map` tigthen hot-path latency at the cost of stricter lifetime invariants and more plumbing.
- Gated latency and `mmap` reduce harness/I/O noise, while OS page faults, clock quantization, and remaining `PriceIndex`/`memchr` work still bound tail behavior (covered next with samply flamegraphs).

## Profiling & Bottlenecks (`samply`)

A `samply` CPU profile of `benchmark_replay` on the AAPL 2012 L5 dataset (`build_release`, ~54 ms total window, 217 samples) shows that I/O buffering is no longer the bottleneck, thus shifting cost into delimiter scanning and book indexing.

![L5_inverted_call_stack](docs/images/L5_inverted_call_stack.png)

### What Worked
- **Zero-copy I/O payoff:** `std::getline`, `std::basic_string::append`, and `__read_nocancel` no longer appear in the hot path, and `__mmap` was negligible in the earlier L5 profile (~0.5%, 1 sample).
- **Clear separation of concerns:** Parser scanning and engine/index operations stay cleanly separated in the inverted call tree, with no allocator thrash dominating the top self-time frames.

### Trade-offs & Remaining Bottlenecks
- **Delimiter scanning dominates parsing:** `_platform_memchr` is the largest self-time bucket at 31% (68 samples), followed by `LobsterParser::next()` self time at 24% (51 samples) and `parse_int_range` at 5.1% (11 samples).
- **Book/index work is now visible:** `PriceIndex::getOrCreate` (8.3%), `std::vector<PriceLevelEntry>::emplace` (4.6%), `FlatOrderMap::insert` (4.6%), and `PriceIndex::erase` (4.6%) account for the next tier of self time.

## Data & Validation

Mercury includes tooling to replay LOBSTER message files and compare the
reconstructed order book against the corresponding LOBSTER reference
snapshots.

The replay infrastructure has been tested using miniature fixtures as well
as real LOBSTER datasets containing 118K+ L1 events and 301K+ L5 events.

### Why full book-state validation currently produces mismatches

LOBSTER distributes reconstructed order-book snapshots together with a filtered message stream. The supplied message stream does not necessarily contain the complete lifecycle of every order present in the initial book.

As a result, the replay can encounter events such as cancellations or executions for orders that were already active before the supplied message
window began. Mercury cannot reconstruct an order that it has never received a submission event for.

This creates a boundary-condition problem:

1. An order exists in the LOBSTER reference book at the beginning of the supplied dataset.
2. Its original submission event occurred outside the supplied message window.
3. Mercury therefore does not have that order in its reconstructed book.
4. A later cancellation or execution referring to that order cannot be applied.
5. From that point onward, Mercury's reconstructed state can diverge from the LOBSTER reference snapshots.

Once the two books diverge, subsequent state comparisons report many additional mismatches even though the underlying matching rules are behaving correctly for the orders observed by Mercury.

The replay engine explicitly tracks these untracked events rather than silently treating them as successful operations.

Therefore, Mercury currently uses the LOBSTER data primarily for **real-world replay, workload testing, and performance measurement**, while full event-by-event book-state equivalence across the filtered dataset is not claimed.

### For running LOBSTER Replay Validation : 

For Level N dataset : 
``` bash
cmake -S . -B build_release -DCMAKE_BUILD_TYPE=Release
cmake --build build_release
./build_release/validate_replay \
    path/to/message.csv \
    path/to/orderbook.csv \
    N
```

## Current Status

**v1.0 Feature Freeze:** Core replay, matching, and benchmarking are complete; further micro-optimizations are parked unless a concrete v2 goal calls for them.

Implemented:
- Limit orders and price-time-priority matching
- Intrusive FIFO price levels
- Slab memory pooling with retirement hooks and `FlatOrderMap` lookups
- Zero-copy `mmap` LOBSTER parser and deterministic historical replay engine
- Latency and throughput benchmarking (`latency_report`, `benchmark_replay`) plus snapshot validation (`validate_replay`)
- GoogleTest unit/integration tests and ASan/UBSan sanitizer builds

## Future Work

- **IOC/FOK Order Support:** Extend matching semantics to handle immediate-or-cancel and fill-or-kill time-in-force instructions.
- **Iceberg Orders:** Add reserve-quantity handling and hidden-liquidity replenishment while preserving price-time priority.
- **Sparse-Set Order Lookup:** Evaluate sparse-set indexing against `FlatOrderMap` for lower-overhead order access.
- **Threshold-recentered `PriceIndex` (tick-offset array + bitmap + spillover map):** Replace the sorted-vector `PriceIndex` with a fixed-width hot band indexed by tick offset (`tick - base_price`) and a bitmap for fast `bestBid`/`bestAsk` scans. Spill out-of-band orders into a secondary map rather than dropping liquidity, and recenter `base_price` only when best prices approach a margin (hysteresis) instead of on every tick move or using a ring buffer alone. Track recenter counts and `p99.9` tail spikes separately from steady-state matching.
- **Flat-array tree comparison:** Benchmark the fixed-band + spillover design against a flat-array tree layout (no window bounds to manage, at the cost of more lookup/traversal steps per level).
- **Binary Market Data Ingestion (NASDAQ ITCH 5.0):** Add direct binary feed parsing alongside CSV replay.
- **Linux Performance Profiling:** Port builds/benchmarks to Linux and measure cache misses, branch mispredictions, and pipeline stalls with `perf`.
- **Hardware-Software Co-Design Extension:** Explore FPGA-oriented packet parsing and preprocessing (e.g., Vitis HLS) as a separate systems study.

## Documentation
Mercury is accompanied by detailed design documentation covering the reasoning behind the system architecture, domain model, replay infrastructure, validation methodology, and performance measurements.

These documents focus on design decisions, invariants, ownership models, complexity guarantees, and trade-offs made during implementation.

- [`Design Principles`](docs/design_principles.md)
- [`Order`](docs/order.md)
- [`PriceLevel`](docs/price_level.md)
- [`PriceIndex`](docs/price_index.md)
- [`BookSide`](docs/book_side.md)
- [`FlatOrderMap`](docs/flat_order_map.md)
- [`OrderBook`](docs/order_book.md)
- [`MemoryPool`](docs/memory_pool.md)
- [`ReplayEngine`](docs/replay_engine.md)
- [`LobsterParser`](docs/lobster_parser.md)
- [`BookValidator`](docs/book_validator.md)

## Author

**Rahul Singh**  
[zenithsoulx.dev@gmail.com](mailto:zenithsoulx.dev@gmail.com)
