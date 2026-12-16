#include <gtest/gtest.h>
#include <vector>
#include "domain/order_book.hpp"

class OrderBookTest : public ::testing::Test {
    protected:
        mercury::OrderBook book;
};

mercury::Order makeBuy(
    mercury::OrderID id,
    mercury::Price price,
    mercury::Quantity qty,
    mercury::SequenceNumber seq = mercury::SequenceNumber{1},
    mercury::EventTimestamp ts = mercury::EventTimestamp{0})
{
    return mercury::Order(
        id,
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        price,
        qty,
        seq,
        ts
    );
}

mercury::Order makeSell(
    mercury::OrderID id,
    mercury::Price price,
    mercury::Quantity qty,
    mercury::SequenceNumber seq = mercury::SequenceNumber{1},
    mercury::EventTimestamp ts = mercury::EventTimestamp{0})
{
    return mercury::Order(
        id,
        mercury::Side::Sell,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        price,
        qty,
        seq,
        ts
    );
}

TEST_F(OrderBookTest, BuyLimitOrderRestsOnEmptyBook)
{
    auto buy = makeBuy(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );
    std::cout << sizeof(mercury::Order) << '\n';
    auto trades = book.submitOrder(buy);
    EXPECT_TRUE(trades.empty());
    EXPECT_FALSE(book.empty());
    EXPECT_EQ(book.orderCount(), 1);
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    ASSERT_NE(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestBid()->price(), mercury::Price{100});
    EXPECT_EQ(book.bestAsk(),nullptr);

}

TEST_F(OrderBookTest, ExactMatchFullFill)
{
    auto sell = makeSell(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );
    auto sell_trades = book.submitOrder(sell);
    EXPECT_TRUE(sell_trades.empty());
    auto buy = makeBuy(
        mercury::OrderID{2},
        mercury::Price{100},
        mercury::Quantity{10}
    );
    auto trades = book.submitOrder(buy);
    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].restingId, mercury::OrderID{1});
    EXPECT_EQ(trades[0].incomingId, mercury::OrderID{2});
    EXPECT_EQ(trades[0].price, mercury::Price{100});
    EXPECT_EQ(trades[0].quantity, mercury::Quantity{10});
    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.orderCount(), 0);
    EXPECT_EQ(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestAsk(), nullptr);
    EXPECT_TRUE(buy.isFilled());
    EXPECT_TRUE(sell.isFilled());
}

TEST_F(OrderBookTest, PartialFill)
{
    auto sell = makeSell(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    book.submitOrder(sell);

    auto buy = makeBuy(
        mercury::OrderID{2},
        mercury::Price{100},
        mercury::Quantity{4}
    );

    auto trades = book.submitOrder(buy);

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].price, mercury::Price{100});
    EXPECT_EQ(trades[0].quantity, mercury::Quantity{4});
    EXPECT_TRUE(buy.isFilled());
    EXPECT_EQ(sell.status(),mercury::OrderStatus::PartiallyFilled);
    EXPECT_EQ(sell.remainingQuantity().get(),6);
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_FALSE(book.contains(mercury::OrderID{2}));
    EXPECT_EQ(book.orderCount(), 1);
    ASSERT_NE(book.bestAsk(), nullptr);
    EXPECT_EQ(book.bestAsk()->price(), mercury::Price{100});
}

TEST_F(OrderBookTest, PriceTimePriority)
{
    auto sellA = makeSell(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{5}
    );

    auto sellB = makeSell(
        mercury::OrderID{2},
        mercury::Price{100},
        mercury::Quantity{5}
    );

    book.submitOrder(sellA);
    book.submitOrder(sellB);

    auto buy = makeBuy(
        mercury::OrderID{3},
        mercury::Price{100},
        mercury::Quantity{7}
    );

    auto trades = book.submitOrder(buy);

    ASSERT_EQ(trades.size(), 2);
    EXPECT_EQ(trades[0].restingId, mercury::OrderID{1});
    EXPECT_EQ(trades[0].quantity, mercury::Quantity{5});
    EXPECT_EQ(trades[1].restingId, mercury::OrderID{2});
    EXPECT_EQ(trades[1].quantity, mercury::Quantity{2});
    EXPECT_TRUE(sellA.isFilled());
    EXPECT_EQ(sellB.status(), mercury::OrderStatus::PartiallyFilled);
    EXPECT_EQ(sellB.remainingQuantity().get(),3);
    EXPECT_TRUE(book.contains(mercury::OrderID{2}));
    EXPECT_FALSE(book.contains(mercury::OrderID{1}));
    EXPECT_FALSE(book.contains(mercury::OrderID{3}));
    EXPECT_EQ(book.orderCount(), 1);
}

TEST_F(OrderBookTest, MultiLevelWalk)
{
    auto ask1 = makeSell(
        mercury::OrderID{1},
        mercury::Price{101},
        mercury::Quantity{5}
    );

    auto ask2 = makeSell(
        mercury::OrderID{2},
        mercury::Price{102},
        mercury::Quantity{7}
    );

    auto ask3 = makeSell(
        mercury::OrderID{3},
        mercury::Price{103},
        mercury::Quantity{4}
    );

    book.submitOrder(ask1);
    book.submitOrder(ask2);
    book.submitOrder(ask3);

    auto buy = makeBuy(
        mercury::OrderID{10},
        mercury::Price{105},
        mercury::Quantity{20}
    );

    auto trades = book.submitOrder(buy);

    ASSERT_EQ(trades.size(), 3);
    EXPECT_EQ(trades[0].price, mercury::Price{101});
    EXPECT_EQ(trades[0].quantity, mercury::Quantity{5});
    EXPECT_EQ(trades[1].price, mercury::Price{102});
    EXPECT_EQ(trades[1].quantity, mercury::Quantity{7});
    EXPECT_EQ(trades[2].price, mercury::Price{103});
    EXPECT_EQ(trades[2].quantity, mercury::Quantity{4});
    EXPECT_TRUE(ask1.isFilled());
    EXPECT_TRUE(ask2.isFilled());
    EXPECT_TRUE(ask3.isFilled());
    EXPECT_FALSE(book.contains(mercury::OrderID{1}));
    EXPECT_FALSE(book.contains(mercury::OrderID{2}));
    EXPECT_FALSE(book.contains(mercury::OrderID{3}));
    EXPECT_TRUE(book.contains(mercury::OrderID{10}));
    EXPECT_EQ(buy.remainingQuantity().get(),4);
    ASSERT_NE(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestBid()->price(), mercury::Price{105});
    EXPECT_EQ(book.orderCount(), 1);
}

TEST_F(OrderBookTest, CancelOrderRemovesRestingOrder)
{
    auto buy = makeBuy(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    book.submitOrder(buy);

    ASSERT_TRUE(book.contains(mercury::OrderID{1}));
    ASSERT_EQ(book.orderCount(), 1u);

    bool cancelled = book.cancelOrder(mercury::OrderID{1});

    EXPECT_TRUE(cancelled);
    EXPECT_FALSE(book.contains(mercury::OrderID{1}));
    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.orderCount(), 0u);
    EXPECT_EQ(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestAsk(), nullptr);
    EXPECT_TRUE(buy.isCancelled());
}

TEST_F(OrderBookTest, CancelMissingOrderReturnsFalse)
{
    EXPECT_FALSE(book.cancelOrder(mercury::OrderID{999}));
}

TEST_F(OrderBookTest, MarketOrderDoesNotRest)
{
    mercury::Order market_buy(
        mercury::OrderID{1},
        mercury::Side::Buy,
        mercury::OrderType::Market,
        mercury::TimeInForce::IOC,
        mercury::Price{1},              // Market orders carry a dummy price, matching logic ignores it.
        mercury::Quantity{10},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );

    auto trades = book.submitOrder(market_buy);

    EXPECT_TRUE(trades.empty());
    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.orderCount(), 0u);
    EXPECT_FALSE(book.contains(mercury::OrderID{1}));
    EXPECT_EQ(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestAsk(), nullptr);
}

TEST_F(OrderBookTest, MarketOrderConsumesLiquidity)
{
    auto sell = makeSell(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    book.submitOrder(sell);

    mercury::Order market_buy(
        mercury::OrderID{2},
        mercury::Side::Buy,
        mercury::OrderType::Market,
        mercury::TimeInForce::IOC,
        mercury::Price{1},
        mercury::Quantity{5},
        mercury::SequenceNumber{2},
        mercury::EventTimestamp{0}
    );

    auto trades = book.submitOrder(market_buy);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].price, mercury::Price{100});
    EXPECT_EQ(trades[0].quantity, mercury::Quantity{5});
    EXPECT_TRUE(market_buy.isFilled());
    EXPECT_FALSE(book.contains(mercury::OrderID{2}));
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_EQ(sell.remainingQuantity(), mercury::Volume{5});
    EXPECT_EQ(book.orderCount(), 1u);
    ASSERT_NE(book.bestAsk(), nullptr);
    EXPECT_EQ(book.bestAsk()->price(), mercury::Price{100});
}

TEST_F(OrderBookTest, BestPriceSelection)
{
    auto bid1 = makeBuy(mercury::OrderID{1}, mercury::Price{100}, mercury::Quantity{10});
    auto bid2 = makeBuy(mercury::OrderID{2}, mercury::Price{105}, mercury::Quantity{10});
    auto bid3 = makeBuy(mercury::OrderID{3}, mercury::Price{103}, mercury::Quantity{10});

    book.submitOrder(bid1);
    book.submitOrder(bid2);
    book.submitOrder(bid3);

    ASSERT_NE(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestBid()->price(), mercury::Price{105});

    auto ask1 = makeSell(mercury::OrderID{4}, mercury::Price{110}, mercury::Quantity{10});
    auto ask2 = makeSell(mercury::OrderID{5}, mercury::Price{108}, mercury::Quantity{10});
    auto ask3 = makeSell(mercury::OrderID{6}, mercury::Price{112}, mercury::Quantity{10});

    book.submitOrder(ask1);
    book.submitOrder(ask2);
    book.submitOrder(ask3);
    ASSERT_NE(book.bestAsk(), nullptr);
    EXPECT_EQ(book.bestAsk()->price(), mercury::Price{108});
}

TEST_F(OrderBookTest, PartialFillPreservesPriceLevel)
{
    auto sell = makeSell(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    book.submitOrder(sell);

    auto buy = makeBuy(
        mercury::OrderID{2},
        mercury::Price{100},
        mercury::Quantity{5}
    );

    auto trades = book.submitOrder(buy);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].price, mercury::Price{100});
    EXPECT_EQ(trades[0].quantity, mercury::Quantity{5});
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_FALSE(book.contains(mercury::OrderID{2}));
    EXPECT_EQ(sell.remainingQuantity(), mercury::Volume{5});
    ASSERT_NE(book.bestAsk(), nullptr);
    EXPECT_EQ(book.bestAsk()->price(), mercury::Price{100});
    EXPECT_EQ(book.orderCount(), 1u);
}

TEST_F(OrderBookTest, CancelPartiallyFilledOrder)
{
    auto sell = makeSell(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    book.submitOrder(sell);

    auto buy = makeBuy(
        mercury::OrderID{2},
        mercury::Price{100},
        mercury::Quantity{4}
    );

    auto trades = book.submitOrder(buy);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(sell.remainingQuantity(), mercury::Volume{6});
    EXPECT_EQ(sell.status(), mercury::OrderStatus::PartiallyFilled);
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_TRUE(book.cancelOrder(mercury::OrderID{1}));
    EXPECT_TRUE(sell.isCancelled());
    EXPECT_FALSE(book.contains(mercury::OrderID{1}));
    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.orderCount(), 0u);
    EXPECT_EQ(book.bestAsk(), nullptr);
}

TEST_F(OrderBookTest, CancelOneOrderAtSharedPriceLevel)
{
    auto buyA = makeBuy(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    auto buyB = makeBuy(
        mercury::OrderID{2},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    book.submitOrder(buyA);
    book.submitOrder(buyB);

    ASSERT_EQ(book.orderCount(), 2u);
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_TRUE(book.contains(mercury::OrderID{2}));
    EXPECT_TRUE(book.cancelOrder(mercury::OrderID{2}));
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_FALSE(book.contains(mercury::OrderID{2}));
    EXPECT_TRUE(buyB.isCancelled());
    EXPECT_EQ(book.orderCount(), 1u);
    ASSERT_NE(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestBid()->price(), mercury::Price{100});
}

TEST_F(OrderBookTest, ExactMultiLevelExhaustion)
{
    auto sell1 = makeSell(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{5}
    );

    auto sell2 = makeSell(
        mercury::OrderID{2},
        mercury::Price{101},
        mercury::Quantity{5}
    );

    auto sell3 = makeSell(
        mercury::OrderID{3},
        mercury::Price{102},
        mercury::Quantity{5}
    );

    book.submitOrder(sell1);
    book.submitOrder(sell2);
    book.submitOrder(sell3);

    auto buy = makeBuy(
        mercury::OrderID{4},
        mercury::Price{102},
        mercury::Quantity{15}
    );

    auto trades = book.submitOrder(buy);

    ASSERT_EQ(trades.size(), 3u);
    EXPECT_EQ(trades[0].price, mercury::Price{100});
    EXPECT_EQ(trades[1].price, mercury::Price{101});
    EXPECT_EQ(trades[2].price, mercury::Price{102});
    EXPECT_TRUE(buy.isFilled());
    EXPECT_FALSE(book.contains(mercury::OrderID{1}));
    EXPECT_FALSE(book.contains(mercury::OrderID{2}));
    EXPECT_FALSE(book.contains(mercury::OrderID{3}));
    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.orderCount(), 0u);
    EXPECT_EQ(book.bestAsk(), nullptr);
}

TEST_F(OrderBookTest, ReduceOrderQuantity)
{
    auto buy = makeBuy(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{10}
    );

    book.submitOrder(buy);

    ASSERT_EQ(book.orderCount(), 1u);
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_EQ(buy.remainingQuantity(), mercury::Volume{10});

    bool reduced = book.reduceOrder(mercury::OrderID{1}, mercury::Quantity{4});

    EXPECT_TRUE(reduced);
    EXPECT_EQ(buy.remainingQuantity(), mercury::Volume{6});
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_EQ(book.orderCount(), 1u);
}

TEST_F(OrderBookTest, ReduceOrderToZero1)
{
    auto buy = makeBuy(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{100}
    );

    book.submitOrder(buy);

    EXPECT_TRUE(book.reduceOrder(mercury::OrderID{1},mercury::Quantity{40}));
    EXPECT_TRUE(book.contains(mercury::OrderID{1}));
    EXPECT_EQ(buy.remainingQuantity(), mercury::Volume{60});
    EXPECT_EQ(book.orderCount(), 1);
    ASSERT_NE(book.bestBid(), nullptr);
    EXPECT_EQ(book.bestBid()->price(), mercury::Price{100});
}

TEST_F(OrderBookTest, ReduceOrderToZeroRemovesOrder)
{
    auto buy = makeBuy(
        mercury::OrderID{1},
        mercury::Price{100},
        mercury::Quantity{100}
    );

    book.submitOrder(buy);

    EXPECT_TRUE(
        book.reduceOrder(
            mercury::OrderID{1},
            mercury::Quantity{100}
        )
    );

    EXPECT_FALSE(book.contains(mercury::OrderID{1}));
    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.orderCount(), 0);
    EXPECT_EQ(book.bestBid(), nullptr);
}

TEST(OrderBookLookupTest, RestingSubmitCancelAndFullReduce) {
    mercury::OrderBook book;
    int retired_count = 0;
    std::vector<mercury::OrderID> retired_ids;

    book.setOnOrderRetired([&](mercury::Order* retired) {
        ++retired_count;
        if (retired != nullptr) {
            retired_ids.push_back(retired->id());
        }
    });

    mercury::Order buy1{
        mercury::OrderID{101}, mercury::Side::Buy, mercury::OrderType::Limit, mercury::TimeInForce::GTC,
        mercury::Price{10000}, mercury::Quantity{50}, mercury::SequenceNumber{1}, mercury::EventTimestamp{1000}
    };
    mercury::Order buy2{
        mercury::OrderID{102}, mercury::Side::Buy, mercury::OrderType::Limit, mercury::TimeInForce::GTC,
        mercury::Price{9990}, mercury::Quantity{80}, mercury::SequenceNumber{2}, mercury::EventTimestamp{1001}
    };

    EXPECT_TRUE(book.submitOrder(buy1).empty());
    EXPECT_TRUE(book.submitOrder(buy2).empty());
    EXPECT_TRUE(book.contains(mercury::OrderID{101}));
    EXPECT_TRUE(book.contains(mercury::OrderID{102}));
    EXPECT_EQ(book.orderCount(), 2u);
    EXPECT_EQ(book.peakActiveOrders(), 2u);

    // Partial reduce on buy1 keeps it present and does not retire
    EXPECT_TRUE(book.reduceOrder(mercury::OrderID{101}, mercury::Quantity{20}));
    EXPECT_TRUE(book.contains(mercury::OrderID{101}));
    EXPECT_EQ(book.orderCount(), 2u);
    EXPECT_EQ(retired_count, 0);

    // Full reduce on buy1 removes it from lookup and triggers retirement hook
    EXPECT_TRUE(book.reduceOrder(mercury::OrderID{101}, mercury::Quantity{30}));
    EXPECT_FALSE(book.contains(mercury::OrderID{101}));
    EXPECT_EQ(book.orderCount(), 1u);
    EXPECT_EQ(retired_count, 1);
    ASSERT_EQ(retired_ids.size(), 1u);
    EXPECT_EQ(retired_ids[0], mercury::OrderID{101});

    // Cancel on buy2 removes it from lookup and triggers retirement hook
    EXPECT_TRUE(book.cancelOrder(mercury::OrderID{102}));
    EXPECT_FALSE(book.contains(mercury::OrderID{102}));
    EXPECT_EQ(book.orderCount(), 0u);
    EXPECT_EQ(retired_count, 2);
}

TEST(OrderBookLookupTest, CrossingOrderRetiresFilledRestingOrders) {
    mercury::OrderBook book;
    std::vector<mercury::OrderID> retired_ids;

    book.setOnOrderRetired([&](mercury::Order* retired) {
        if (retired != nullptr) {
            retired_ids.push_back(retired->id());
        }
    });

    mercury::Order ask1{
        mercury::OrderID{201}, mercury::Side::Sell, mercury::OrderType::Limit, mercury::TimeInForce::GTC,
        mercury::Price{10050}, mercury::Quantity{30}, mercury::SequenceNumber{1}, mercury::EventTimestamp{2000}
    };
    mercury::Order ask2{
        mercury::OrderID{202}, mercury::Side::Sell, mercury::OrderType::Limit, mercury::TimeInForce::GTC,
        mercury::Price{10050}, mercury::Quantity{40}, mercury::SequenceNumber{2}, mercury::EventTimestamp{2001}
    };

    EXPECT_TRUE(book.submitOrder(ask1).empty());
    EXPECT_TRUE(book.submitOrder(ask2).empty());
    EXPECT_EQ(book.orderCount(), 2u);

    // Incoming buy sweeps ask1 (30) and partially fills ask2 (20 of 40)
    mercury::Order incoming_buy{
        mercury::OrderID{203}, mercury::Side::Buy, mercury::OrderType::Limit, mercury::TimeInForce::GTC,
        mercury::Price{10050}, mercury::Quantity{50}, mercury::SequenceNumber{3}, mercury::EventTimestamp{2002}
    };

    auto trades = book.submitOrder(incoming_buy);
    EXPECT_EQ(trades.size(), 2u);
    EXPECT_FALSE(book.contains(mercury::OrderID{201}));
    EXPECT_TRUE(book.contains(mercury::OrderID{202}));
    EXPECT_FALSE(book.contains(mercury::OrderID{203}));
    EXPECT_EQ(book.orderCount(), 1u);
    ASSERT_EQ(retired_ids.size(), 1u);
    EXPECT_EQ(retired_ids[0], mercury::OrderID{201});
}