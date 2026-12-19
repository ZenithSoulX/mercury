# LOBSTER Parser

## Purpose 
`LobsterParser` parses historical NASDAQ TotalView-ITCH message streams distributed in LOBSTER CSV format into typed Mercury events for replay, validation, and benchmarking.

Rather than copying lines through `std::ifstream` and `std::getline` buffers, `LobsterParser` uses read-only `mmap` and `memchr`-based slicing so `ReplayEngine` can drive deterministic matching and latency measurement on real order flow.

## Responsibilities

`LobsterParser` is responsible for:
- Mapping LOBSTER `message.csv` files read-only via `mmap` and managing descriptor/mapping cleanup.

- Slicing records on line boundaries (including CRLF/EOF handling) and parsing typed event fields (`timestamp`, `event_type`, `order_id`, `size`, `price`, `direction`).

- Reporting malformed-line, bounds, or missing-file errors clearly and safely.

`LobsterParser` is **not** responsible for:
- Assigning replay sequence numbers or owning `Order` lifetimes (`ReplayEngine` / `MemoryPool`).

- Enforcing price-time priority, matching orders, or mutating `OrderBook` state.

- Comparing reconstructed book state against `orderbook.csv` reference snapshots (`LobsterOrderbookParser` / `BookValidator`).

## Data Model
```cpp
class LobsterParser {
        public :
            explicit LobsterParser(const std::string& path);
            ~LobsterParser();
            LobsterParser(const LobsterParser&) = delete;
            LobsterParser& operator=(const LobsterParser&) = delete;

            [[nodiscard]] bool good() const noexcept;
            [[nodiscard]] std::optional<LobsterMessage> next();
        
        private :
            int fd_ = -1;
            const char* mapped_ = nullptr;
            std::size_t mapped_size_ = 0;
            const char* curr_ = nullptr;
            const char* end_ = nullptr; 
            bool valid_ = false;
```

## Design Decisions
### Read-Only `mmap` + `memchr` Over `std::ifstream` + `std::getline`
Earlier versions buffered lines through `std::ifstream` and `std::getline`, paying extra copy and syscall overhead before dispatch even started. Switching to read-only `mmap` with `memchr` line slicing eliminated `__read_nocancel` and `std::basic_string::append` from the L5 samply profile.

### Trimming std::from_chars / std::string_view::find Overhead
Repeated generic delimiter searches and parser-wrapper overhead added measurable cost on 100k–300k event files. Narrowing integer parsing to direct range helpers (`parse_int_range`) keeps field extraction focused, though `_platform_memchr` (31% self time) and `LobsterParser::next()` (24% self time) remain the primary parsing hotspots in the 54 ms samply capture.

### Zero-Copy Views vs. Owning Strings
Returning views/typed structs over the mapped region avoids per-row heap allocations during replay, at the cost of tying view lifetimes to the parser's mapping lifetime.

## Complexity 
| Operation | Complexity | Notes |
|-----------|------------|-------|
| Open | O(1) seyup | OS page faults occur lazily on first touch |
| `next()` scan | O(L) | L = record length via `memchr` + fixed-column integer parsing |
| Close/unmap | O(1) | Releases mapping and descriptor |

## Future Extensions
- **Direct binary feeds (NASDAQ ITCH 5.0):** Add a binary decoder alongside CSV replay to remove text-delimiter scanning altogether.

- **SIMD / chunked newline scanning:** Evaluate whether vectorized delimiter checks beat `memchr` on Linux `perf` runs.

- **Prefetch / advice tuning:** Test `madvise` hints (`MADV_SEQUENTIAL` / `MADV_WILLNEED`) across cold vs. warm cache runs.


`Last updated` : 19th Dec 2026