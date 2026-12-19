# MemoryPool

## Purpose 
`MemoryPool` provides slab-backed allocation and deterministic retirement for Order objects (and fixed-size pool slots) in Mercury.

During historical replay and matching, orders are created, matched, reduced, and cancelled at high frequency. `MemoryPool` replaces per-order heap allocation and ad-hoc storage lifetimes with contiguous slabs and explicit recycling hooks so hot-path allocations stay predictable.

## Responsibilites
`MemoryPool` is responsible for:
- Allocating fixed-size `Order` storage from pre-sized slabs with stable addresses.

- Recycling freed slots through a free list / retirement workflow without per-event OS heap churn.

- Enforcing alignment and capacity invariants across slab growth.

- Exposing retirement hooks so dependent indexes or observers can react safely when an order slot is reclaimed.

`MemoryPool` is **not** responsible for:
- Matching logic, price-time priority, or `OrderBook` state transitions.

- Validating trading rules (`OrderID` uniqueness, price/quantity constraints).

- Deciding when an order is logically cancelled or filled (that is driven by `OrderBook` / `ReplayEngine`).

- Governing cross-symbol session boundaries (future `Exchange` layer).

## Data Model 
Conceptually, the pool organizes storage into contiguous slabs paired with an intrusive or side-band free list and a retirement callback:

MemoryPool
├── slabs_          (contiguous blocks of Order storage)
├── head_      (reusable slot chain for O(1) pop/push)
├── active_count_   (live slots currently in use)
├── capacity_       (total slots across allocated slabs)
└── on_retire_      (optional retirement hook invoked on reclamation)

## Invariants 
- **Address stability:** Once an `Order` slot is handed out, its address remains valid until explicitly retired/reclaimed.

- **No double-free:** Reclaiming an already-free slot is rejected (assertions in debug/sanitizer builds).

- **Conservation of slots:** `active_count_ + free_slots == capacity_`.

- **Retirement ordering:** Any retirement hook runs before the slot is eligible for reuse, preventing ABA/stale-pointer reuse bugs.

## Design Decisions
### Slab Pool + Retirement Hook Over Raw std::deque
Earlier replay prototypes leaned on `std::deque<Order>` for address stability, which left retired entries lingering in storage and made reuse implicit. Moving to a slab pool with a retirement hook makes slot reclamation explicit and keeps hot-path allocations off the general allocator.

### Non-Owning Consumers
`OrderBook`, `BookSide`, and `PriceLevel` hold non-owning `Order*` pointers. Ownership stays at the replay/engine boundary so lifetime rules are centralized and `Order` copy/move operations remain deleted.

### Growth Trade-Offs
Pre-sizing slabs amortizes growth during steady-state replay (such as AAPL L1/L5 where peak active orders stay in the low thousands). Slab expansion still triggers a cold allocation spike, which is why `max` tail latencies remain sensitive to OS/allocator events even when `p50`–`p99.9` are tight.

## Ownership 
ReplayEngine / Engine Boundary
    │
    ├── owns MemoryPool (slabs + retirement hook)
    │
    ├── OrderBook -------- non-owning Order*
    ├── PriceLevel ------- non-owning Order* (intrusive FIFO)
    └── FlatOrderMap ----- OrderID -> Order*

## Complexity 

| Operation | Complexity | Notes |
|-----------|------------|-------|
| Acquire slot | O(1) amortized | O(1) from free list; slab growth only on exhaustion |
| Retire | O(1) | Pushes slot back to free list after hook |
| Peak memory | O(peak live) | Subject to slab granularity and fragmentation |


`Last Updated`: 19th Dec 2026