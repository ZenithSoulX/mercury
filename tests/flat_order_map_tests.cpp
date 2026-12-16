#include <gtest/gtest.h>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "domain/flat_order_map.hpp"

struct DummyOrder{
    int tag = 0;
};

TEST(FlatOrderMapTest, EmptyAndMissingLookup){
    mercury::FlatOrderMap map(16);
    EXPECT_TRUE(map.empty());
    EXPECT_EQ(map.size(), 0u);
    EXPECT_FALSE(map.contains(mercury::OrderID{69}));
    EXPECT_EQ(map.find(mercury::OrderID{69}), nullptr);
    EXPECT_FALSE(map.erase(mercury::OrderID{69}));
}

TEST(FlatOrderMapTest, InsertFindContainsErase){
    mercury::FlatOrderMap map(16);
    DummyOrder a{100};
    DummyOrder b{200};

    auto* pa = reinterpret_cast<mercury::Order*>(&a);
    auto* pb = reinterpret_cast<mercury::Order*>(&b);

    EXPECT_TRUE(map.insert(mercury::OrderID{1}, pa));
    EXPECT_TRUE(map.insert(mercury::OrderID{2}, pb));
    EXPECT_EQ(map.size(), 2u);
    EXPECT_FALSE(map.empty());

    EXPECT_TRUE(map.contains(mercury::OrderID{1}));
    EXPECT_TRUE(map.contains(mercury::OrderID{2}));
    EXPECT_EQ(map.find(mercury::OrderID{1}), pa);
    EXPECT_EQ(map.find(mercury::OrderID{2}), pb);

    EXPECT_TRUE(map.erase(mercury::OrderID{1}));
    EXPECT_EQ(map.size(), 1u);
    EXPECT_FALSE(map.contains(mercury::OrderID{1}));
    EXPECT_EQ(map.find(mercury::OrderID{1}), nullptr);
    EXPECT_TRUE(map.contains(mercury::OrderID{2}));
    EXPECT_FALSE(map.erase(mercury::OrderID{1}));
}

TEST(FlatOrderMapTest, ReinsertAfterEraseReusesTombstone){
    mercury::FlatOrderMap map(16);
    std::vector<DummyOrder> orders(10);
    for(std::size_t i = 0; i < orders.size(); ++i){
        orders[i].tag = static_cast<int>(i + 1);
        EXPECT_TRUE(map.insert(mercury::OrderID{1000 + i*16}, reinterpret_cast<mercury::Order*>(&orders[i])));
    }

    EXPECT_TRUE(map.erase(mercury::OrderID{1000 + 2*16}));
    EXPECT_TRUE(map.erase(mercury::OrderID{1000 + 5*16}));
    EXPECT_EQ(map.size(), 8u);

    DummyOrder extra1{777};
    DummyOrder extra2{888};
    EXPECT_TRUE(map.insert(mercury::OrderID{9001}, reinterpret_cast<mercury::Order*>(&extra1)));
    EXPECT_TRUE(map.insert(mercury::OrderID{9002}, reinterpret_cast<mercury::Order*>(&extra2)));
    EXPECT_EQ(map.size(), 10u);

    EXPECT_EQ(map.find(mercury::OrderID{9001}), reinterpret_cast<mercury::Order*>(&extra1));
    EXPECT_EQ(map.find(mercury::OrderID{9002}), reinterpret_cast<mercury::Order*>(&extra2));
    for (std::size_t i = 0; i < orders.size(); ++i) {
        if (i == 2 || i == 5) {
            EXPECT_FALSE(map.contains(mercury::OrderID{1000 + i * 16}));
        } else {
            EXPECT_EQ(map.find(mercury::OrderID{1000 + i * 16}), reinterpret_cast<mercury::Order*>(&orders[i]));
        }
    }
}

TEST(FlatOrderMapTest, TriggersRehashAndMatchesReferenceMap) {
    mercury::FlatOrderMap map(16);
    std::unordered_map<std::uint64_t, mercury::Order*> expected;
    std::vector<DummyOrder> pool(500);

    for (std::uint64_t i = 0; i < 500; ++i) {
        pool[i].tag = static_cast<int>(i);
        const std::uint64_t id = i * 2654435761ULL + 7;
        auto* ptr = reinterpret_cast<mercury::Order*>(&pool[i]);
        ASSERT_TRUE(map.insert(mercury::OrderID{id}, ptr));
        expected[id] = ptr;
    }

    EXPECT_EQ(map.size(), expected.size());
    for (const auto& [id, ptr] : expected) {
        EXPECT_EQ(map.find(mercury::OrderID{id}), ptr);
    }

    for (std::uint64_t i = 0; i < 500; i += 2) {
        const std::uint64_t id = i * 2654435761ULL + 7;
        EXPECT_TRUE(map.erase(mercury::OrderID{id}));
        expected.erase(id);
    }

    for (std::uint64_t i = 1000; i < 1200; ++i) {
        const std::uint64_t id = i * 13 + 3;
        auto* ptr = reinterpret_cast<mercury::Order*>(&pool[i % 500]);
        ASSERT_TRUE(map.insert(mercury::OrderID{id}, ptr));
        expected[id] = ptr;
    }

    EXPECT_EQ(map.size(), expected.size());
    for (const auto& [id, ptr] : expected) {
        EXPECT_EQ(map.find(mercury::OrderID{id}), ptr);
    }
}