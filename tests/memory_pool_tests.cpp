#include <gtest/gtest.h>
#include "domain/memory_pool.hpp"
#include "domain/order.hpp"

TEST(MemoryPoolTest, SmallAllocation){
    mercury::MemoryPool<mercury::Order> pool(3);

    auto* p1 = pool.allocate(
        mercury::OrderID{1},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    auto* p2 = pool.allocate(
        mercury::OrderID{2},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    auto* p3 = pool.allocate(
        mercury::OrderID{3},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    auto* p4 = pool.allocate(
        mercury::OrderID{4},
        mercury::Side::Sell,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );

    EXPECT_NE(p1, nullptr);
    EXPECT_NE(p2, nullptr);
    EXPECT_NE(p3, nullptr);

    EXPECT_EQ(p4, nullptr);

    pool.destroy(p1);
    pool.destroy(p2);
    pool.destroy(p3);
}

TEST(MemoryPoolTest, SlotReuse){
    mercury::MemoryPool<mercury::Order> pool(3);

    auto* p1 = pool.allocate(
        mercury::OrderID{1},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    auto* p2 = pool.allocate(
        mercury::OrderID{2},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    auto* p3 = pool.allocate(
        mercury::OrderID{3},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );

    pool.destroy(p1);
    auto* p4 = pool.allocate(
        mercury::OrderID{1},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    EXPECT_NE(p4, nullptr);
    EXPECT_EQ(p1, p4);

    auto* p5 = pool.allocate(
        mercury::OrderID{4},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    EXPECT_EQ(p5, nullptr);

    pool.destroy(p2);
    pool.destroy(p3);
    pool.destroy(p4);
}

TEST(MemoryPoolTest, DestroyNullptrIsSafe){
    mercury::MemoryPool<mercury::Order> pool(3);

    auto* p1 = pool.allocate(
        mercury::OrderID{1},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );
    auto* p2 = pool.allocate(
        mercury::OrderID{2},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );

    pool.destroy(nullptr);

    auto* p3 = pool.allocate(
        mercury::OrderID{3},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );

    EXPECT_NE(p3, nullptr);

    pool.destroy(p1);
    pool.destroy(p2);
    pool.destroy(p3);
}

TEST(MemoryPoolTest, ZeroCapacity){
    mercury::MemoryPool<mercury::Order> pool(0);

    auto* p1 = pool.allocate(
        mercury::OrderID{1},
        mercury::Side::Buy,
        mercury::OrderType::Limit,
        mercury::TimeInForce::GTC,
        mercury::Price{10},
        mercury::Quantity{100},
        mercury::SequenceNumber{1},
        mercury::EventTimestamp{0}
    );

    EXPECT_EQ(p1, nullptr);
}