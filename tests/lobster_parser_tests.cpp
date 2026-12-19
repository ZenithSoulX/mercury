#include <gtest/gtest.h>
#include "replay/lobster_parser.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
    std::string mini_message_path() {
        const std::filesystem::path here(__FILE__);
        return (here.parent_path() / "fixtures" / "mini_message.csv").string();
    }
}

TEST(LobsterParserTest, OpensValidFileSuccessfully) {
    const std::string path = mini_message_path();
    std::cout
        << "Current path: "
        << std::filesystem::current_path()
        << '\n';
    std::ifstream f(path);
    std::cout << "Fixture path: " << path << '\n';
    mercury::LobsterParser parser(path);
    std::cout << "Parser good = " << parser.good() << '\n';
    EXPECT_TRUE(parser.good());
}

TEST(LobsterParserTest, FailsGracefullyOnMissingFile) {
    mercury::LobsterParser parser("this_file_does_not_exist.csv");
    EXPECT_FALSE(parser.good());
}

TEST(LobsterParserTest, ParsesAllNineRows) {
    mercury::LobsterParser parser(mini_message_path());
    ASSERT_TRUE(parser.good());

    int count = 0;
    while (parser.next().has_value()) {
        ++count;
    }
    EXPECT_EQ(count, 9);
}

TEST(LobsterParserTest, ParsesFirstRowFieldsExactly) {
    mercury::LobsterParser parser(mini_message_path());
    ASSERT_TRUE(parser.good());

    auto msg = parser.next();
    ASSERT_TRUE(msg.has_value());

    EXPECT_EQ(msg->timestamp, 34200'100000000ULL);
    EXPECT_EQ(msg->event_type, mercury::LobsterEventType::Submission);
    EXPECT_EQ(msg->order_id, 1001u);
    EXPECT_EQ(msg->size, 100u);
    EXPECT_EQ(msg->price, 1000000u);
    EXPECT_EQ(msg->direction, 1);
}

TEST(LobsterParserTest, ParsesPartialCancellationRow) {
    mercury::LobsterParser parser(mini_message_path());
    ASSERT_TRUE(parser.good());

    for (int i = 0; i < 8; ++i) {
        ASSERT_TRUE(parser.next().has_value());
    }
    auto msg = parser.next();
    ASSERT_TRUE(msg.has_value());

    EXPECT_EQ(msg->event_type,mercury::LobsterEventType::PartialCancellation);
    EXPECT_EQ(msg->order_id, 1006u);
    EXPECT_EQ(msg->size, 50u);
    EXPECT_EQ(msg->price, 1000000u);
    EXPECT_EQ(msg->direction, -1);
}

TEST(LobsterParserTest, ReturnsNulloptAfterLastRow) {
    mercury::LobsterParser parser(mini_message_path());
    ASSERT_TRUE(parser.good());

    for (int i = 0; i < 9; ++i) {
        ASSERT_TRUE(parser.next().has_value());
    }
    EXPECT_FALSE(parser.next().has_value());
}