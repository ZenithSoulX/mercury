#pragma once
#include "lobster_parser.hpp"
#include "domain/order_book.hpp"
#include "domain/memory_pool.hpp"
#include <string>
#include <cstddef>
#include <deque>
#include <vector>
#include <cstdint>

namespace mercury {
    class ReplayEngine {
        public :
            ReplayEngine(const std::string& path, OrderBook& book);
            ReplayEngine(const ReplayEngine&) = delete;
            ReplayEngine(const ReplayEngine&&) = delete;
            ReplayEngine& operator=(const ReplayEngine&) = delete;
            ReplayEngine& operator=(const ReplayEngine&&) = delete;
            bool step();
            std::size_t runAll();
            std::size_t hiddenExecutionCount() const noexcept;
            std::size_t haltCount() const noexcept;
            [[nodiscard]] bool good() const noexcept;
            std::size_t untrackedPartialCancelCount() const noexcept;
            std::size_t untrackedDeletionCount() const noexcept;
            std::size_t untrackedVisibleExecutionCount() const noexcept;
            std::size_t tradeCount() const noexcept;
            [[nodiscard]] const std::vector<std::int64_t>& submitLatencies() const noexcept;
            [[nodiscard]] const std::vector<std::int64_t>& cancelLatencies() const noexcept;
            [[nodiscard]] const std::vector<std::int64_t>& reduceLatencies() const noexcept;
            [[nodiscard]] void setRecordLatencies(bool enabled) noexcept { record_latencies_ = enabled; }

        private :
            LobsterParser parser_;
            OrderBook& book_;
            std::size_t hidden_execution_count_ =0;
            std::size_t halt_count_ =0;
            std::size_t untracked_partial_cancel_count_ =0;
            std::size_t untracked_deletion_count_ =0;
            std::size_t untracked_visible_execution_count_ =0;
            std::size_t trade_count_ =0;
            void dispatch(const LobsterMessage& msg);
            MemoryPool<Order> order_pool; // Storage for orders to ensure they remain valid while in the book. Orders are moved into the book and removed when filled or cancelled.
            std::uint64_t next_sequence_ =0; // sequence number.
            enum class LatencyMode {Disabled, Enabled};
            std::vector<Trade> trade_scratch_;
            bool record_latencies_ = false;
            std::vector<std::int64_t> submit_latencies_ns_;
            std::vector<std::int64_t> cancel_latencies_ns_;
            std::vector<std::int64_t> reduce_latencies_ns_;
    };  
}