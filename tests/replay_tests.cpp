#include <gtest/gtest.h>
#include "replay/replay_engine.hpp"
#include "domain/order_book.hpp"

TEST(ReplayEngineTest, MiniFileProducesExpectedFinalBookState) {
    mercury::OrderBook book;
    mercury::ReplayEngine engine("../../tests/fixtures/mini_message.csv", book);

    std::size_t processed = engine.runAll();
    EXPECT_EQ(processed, 9u);

    EXPECT_EQ(book.orderCount(), 1u);
    EXPECT_EQ(book.bestBid(), nullptr);

    ASSERT_NE(book.bestAsk(), nullptr);
    EXPECT_EQ(book.bestAsk()->price(), mercury::Price{1001000});
    EXPECT_EQ(book.bestAsk()->totalVolume(), mercury::Volume{300});

    EXPECT_FALSE(book.contains(mercury::OrderID{1001}));
    EXPECT_FALSE(book.contains(mercury::OrderID{1002}));
    EXPECT_FALSE(book.contains(mercury::OrderID{1003}));
    EXPECT_FALSE(book.contains(mercury::OrderID{1004}));
    EXPECT_TRUE(book.contains(mercury::OrderID{1005}));
    EXPECT_FALSE(book.contains(mercury::OrderID{1006}));

    EXPECT_EQ(engine.hiddenExecutionCount(), 0u);
    EXPECT_EQ(engine.haltCount(), 0u);
}
