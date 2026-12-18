#include "replay/replay_engine.hpp"
#include "domain/memory_pool.hpp"
#include <cassert>
#include <iostream>
#include <chrono>

namespace mercury {
    ReplayEngine::ReplayEngine(const std::string& path, OrderBook& book)
     : parser_(path), book_(book){
        book_.setOnOrderRetired([this](Order* order){
            order_pool.destroy(order);
        });
     }
    bool ReplayEngine::step(){
        auto msg = parser_.next();
        if(!msg.has_value()) return false;
        dispatch(*msg);
        return true;
    }
    std::size_t ReplayEngine::runAll(){
        std::size_t count =0;
        while(step()) count++;
        return count;
    }
    bool ReplayEngine::good() const noexcept {
        return parser_.good();
    }
    std::size_t ReplayEngine::tradeCount() const noexcept {
        return trade_count_;
    }
    std::size_t ReplayEngine::hiddenExecutionCount() const noexcept {
        return hidden_execution_count_;
    }
    std::size_t ReplayEngine::haltCount() const noexcept {
        return halt_count_;
    }
    std::size_t ReplayEngine::untrackedPartialCancelCount() const noexcept {
        return untracked_partial_cancel_count_;
    }
    std::size_t ReplayEngine::untrackedDeletionCount() const noexcept {
        return untracked_deletion_count_;
    }
    std::size_t ReplayEngine::untrackedVisibleExecutionCount() const noexcept {
        return untracked_visible_execution_count_;
    }
    const std::vector<std::int64_t>& ReplayEngine::submitLatencies() const noexcept {
        return submit_latencies_ns_;
    }
    const std::vector<std::int64_t>& ReplayEngine::cancelLatencies() const noexcept {
        return cancel_latencies_ns_;
    }
    const std::vector<std::int64_t>& ReplayEngine::reduceLatencies() const noexcept {
        return reduce_latencies_ns_;
    }
    void ReplayEngine::dispatch(const LobsterMessage& msg){
        switch(msg.event_type){
            case LobsterEventType::Submission : {
                Side side = (msg.direction ==1)?Side::Buy:Side::Sell;
                Order* new_order = order_pool.allocate(
                    OrderID{msg.order_id},
                    side,
                    OrderType::Limit,
                    TimeInForce::GTC,
                    Price{static_cast<std::int64_t>(msg.price)},
                    Quantity{msg.size},
                    SequenceNumber{next_sequence_++},
                    EventTimestamp{msg.timestamp}
                );
                if(!new_order) break;
                if(record_latencies_){
                    const auto t0 = std::chrono::steady_clock::now();
                    book_.submitOrder(*new_order, trade_scratch_);
                    const auto t1 = std::chrono::steady_clock::now();
                    submit_latencies_ns_.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(t1-t0).count());
                } else {
                    book_.submitOrder(*new_order, trade_scratch_);
                }

                trade_count_ += trade_scratch_.size();
                if(!new_order->isActive()){
                    order_pool.destroy(new_order);
                }
                break;
            }
            case LobsterEventType::PartialCancellation : {
                bool found = false;
                if(record_latencies_){
                    const auto t0 = std::chrono::steady_clock::now();
                    found = book_.reduceOrder(OrderID{msg.order_id}, Quantity{msg.size});
                    const auto t1 = std::chrono::steady_clock::now();
                    reduce_latencies_ns_.push_back(
                        std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
                }else{
                    found = book_.reduceOrder(OrderID{msg.order_id}, Quantity{msg.size});
                }
                if(!found){
                    untracked_partial_cancel_count_++;
                }
                break;
            }
            case LobsterEventType::Deletion : {
                bool flag = false;
                if (record_latencies_) {
                    const auto t0 = std::chrono::steady_clock::now();
                    flag = book_.cancelOrder(OrderID{msg.order_id});
                    const auto t1 = std::chrono::steady_clock::now();
                    cancel_latencies_ns_.push_back(
                        std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
                } else {
                    flag = book_.cancelOrder(OrderID{msg.order_id});
                }
                if (!flag) {
                    untracked_deletion_count_++;
                }
                break;
            }
            case LobsterEventType::VisibleExecution : {
                //Checkpoint only - no action.
                break;
            }
            case LobsterEventType::HiddenExecution : {
                //Currently out of scope for L1
                hidden_execution_count_++;
                break;
            }
            case LobsterEventType::TradingHalt : {
                //Currently out of scope from L1 dataset
                halt_count_++;
                break;
            }
            default : assert(false && "Unrecognized Event type for LOBSTER dataset");
        }
    }
}