# FlatOrderMap

## Purpose 
`FlatOrderMap` provides fast, cache-friendly `OrderID -> Order*` lookup for active resting orders in Mercury.

During historical replay and matching, cancellations, reductions, and fills constantly look up orders by `OrderID`.`FlatOrderMap` replaces general-purpose bucketed hash containers where appropriate so lookup, insertion, and erasure stay predictable under real order-flow workloads.

## Responsibilities 
`FlatOrderMap` is responsible for:
- Mapping active `OrderID` values to non-owning `Order*` pointers.

- Supporting fast lookup, insertion, and removal as orders rest, match, or cancel.

- Managing load-factor growth and tombstone/slot reuse to keep probe chains bounded.

`FlatOrderMap` is **not** responsible for:
- Owning `Order` objects or deciding when an order is retired from `MemoryPool`.

- Enforcing price-time priority or matching logic (`OrderBook` / `BookSide`).

- Generating trades or tracking book-wide snapshot invariants (`BookValidator`).

## Data Model
Conceptually, `FlatOrderMap` stores entries in a flat, contiguous table (keyed by `OrderID` with `Order*` values and occupancy/tombstone state) rather than allocating separate linked-list nodes per bucket:

FlatOrderMap
├── slots_          (contiguous array of OrderID + Order* + state)
├── size_           (number of active mappings)
├── tombstones_     (reclaimable deleted slots, if open-addressed)
└── capacity_       (current table size / resize threshold)

## Invariants
- **Unique active keys:** At most one live mapping exists per active `OrderID`.

- **Pointer validity:** Every stored `Order*` points to a live, non-retired Order managed by the replay/engine storage layer.

- **Count consistency:** `size_` matches the exact number of live `OrderID -> Order*` entries.

- **Erase safety:** Removing a missing or already-erased `OrderID` is a safe no-op (or returns `false`).

## Design Decisions
### Replacing `std::deque` / Node-Heavy Lookups
Earlier prototypes relied on `std::deque` backed storage and standard hash-table lookups, which added pointer indirection and cache misses on cancels and reductions. Moving to `FlatOrderMap` keeps key-value storage contiguous and reduces per-lookup overhead during replay.

### Non-Owning Pointers
`FlatOrderMap` stores `Order*` rather than owning pointers. Order lifetime stays centralized in `MemoryPool` / the replay boundary, and `Order` copy/move operations remain deleted so stored pointers stay stable.

### Trade-Offs vs `std::unordered_map`
Contiguous tables improve cache locality and avoid per-entry heap allocations, at the cost of handling load-factor resizing, probing variance under high churn, and tombstone accumulation if deletes outpace inserts.

## Ownership 
OrderBook / Replay Boundary
    │
    ├── owns FlatOrderMap (OrderID -> Order*)
    │
    └── values point to Order* (owned by MemoryPool / engine boundary)


## Complexity 

| Operation | Complexity | Notes |
|-----------|------------|-------|
| Lookup (`find`) | O(1) average | Contiguous probe; degrades under high load/tombstones |
| Insert | O(1) amortized | Rehashes/grows when load threshold is exceeded |
| Erase | O(1) average | Marks/reclaims slot; no per-node heap free |


`Last Updated`: 19th Dec 2026