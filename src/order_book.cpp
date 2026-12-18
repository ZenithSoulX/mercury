#include "domain/order_book.hpp"
#include <cassert>
#include <algorithm>

namespace mercury {
    //TODO : Add FOK, IOC, Iceberg and other advanced order types/time_in_force.
namespace {
    bool crosses(const Order& incoming, Price resting_price){
        if(incoming.type() == OrderType::Market){
            return true;
        }
        return incoming.side() == Side::Buy ? incoming.price() >= resting_price : incoming.price() <= resting_price;
    }
}
    PriceLevel* OrderBook::bestBid() noexcept {return bids_.best();}
    PriceLevel* OrderBook::bestAsk() noexcept {return asks_.best();}
    const PriceLevel* OrderBook::bestBid() const noexcept {return bids_.best();}
    const PriceLevel* OrderBook::bestAsk() const noexcept {return asks_.best();}
    bool OrderBook::contains(OrderID id) const noexcept {
        return order_lookup_.find(id) != nullptr;
    }
    bool OrderBook::empty() const noexcept {
        return order_lookup_.empty();
    }
    std::size_t OrderBook::orderCount() const noexcept {
        return order_lookup_.size(); // All orders in order_lookup_ are active resting orders.
    }
    std::size_t OrderBook::peakActiveOrders() const noexcept {
        return peak_active_orders_;
    }
    bool OrderBook::cancelOrder(OrderID id){
        auto it = order_lookup_.find(id);
        if(it == nullptr){
            return false;
        }
        //First cancel the order before removing it from the book. This ensures that the order's state is updated before it is removed from the book.
        Order* order = it;
        assert(order != nullptr && "OrderLocation points to null order");
        PriceLevel* level = order->level_;
        assert(level != nullptr && "OrderLocation points to null PriceLevel");
        Side side = order->side();
        BookSide& bookside = (side == Side::Buy) ? bids_ : asks_;
        order->cancel();
        bookside.removeOrder(*order);
        order_lookup_.erase((*it).id());
        if(retirement_hook){
            retirement_hook(order);
        }
        return true;
    }

    void OrderBook::submitOrder(Order& incoming, std::vector<Trade>& trades_out) {
        trades_out.clear();
        BookSide& own_side = (incoming.side() == Side::Buy) ? bids_ : asks_;
        BookSide& opposing_side = (incoming.side() == Side::Buy) ? asks_ : bids_;
        while (incoming.isActive()) {
            PriceLevel* level = opposing_side.best();
            if (level == nullptr || !crosses(incoming, level->price())) {
                break;
            }
            Order& resting_order = level->front();
            std::uint64_t matched_amt = std::min(incoming.remainingQuantity().get(), resting_order.remainingQuantity().get());
            Quantity matched{matched_amt};
            incoming.fill(matched);
            resting_order.fill(matched);
            level->reduceVolume(matched);
            trades_out.push_back(Trade{
                incoming.id(), resting_order.id(),
                level->price(), matched, incoming.timestamp()
            });
            if (resting_order.isFilled()) {
                auto it = order_lookup_.find(resting_order.id());
                assert(it != nullptr && "Resting order matched but missing from order_lookup_");
                Order* retired = it;
                opposing_side.removeOrder(*it);
                order_lookup_.erase((*it).id());
                if (retirement_hook) {
                    retirement_hook(retired);
                }
            }
        }
        if (incoming.isActive() && (incoming.type() == OrderType::Limit || incoming.type() == OrderType::Iceberg)) {
            own_side.addOrder(incoming);
            order_lookup_.insert(incoming.id(), &incoming);
            peak_active_orders_ = std::max(peak_active_orders_, order_lookup_.size());
        }
    }

    std::vector<Trade> OrderBook::submitOrder(Order& incoming) {
        std::vector<Trade> trades;
        submitOrder(incoming, trades);
        return trades;
    }
    bool OrderBook::reduceOrder(OrderID id, Quantity amount){
        auto it = order_lookup_.find(id);
        if(it == nullptr){
            return false; //no-op - mirrors cancelOrder's missing-id convention.
        }
        Order* order = it;
        if(amount.get()>=order->remaining_quantity_.get()){
            return cancelOrder(id); //if reduction is greater than current amount : cancel the order.
        }
        assert(order!=nullptr && "OrderLocation points to null order");
        order->reduceQuantity(amount);
        order->level()->reduceVolume(amount);
        return true;
    }
}