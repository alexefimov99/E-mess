#include <gtest/gtest.h>
#include "../../src/utils/logger.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

TEST(LoggerTest, ConcurrentWrites_KeepEveryLineWhole) {
    constexpr int THREADS = 8;
    constexpr int MESSAGES = 200;
    const std::string tag = "concurrent-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());

    auto logger = Logger::getInstance();
    std::vector<std::jthread> threads;
    for (int t = 0; t < THREADS; ++t) {
        threads.emplace_back([&, t] {
            for (int i = 0; i < MESSAGES; ++i) {
                logger->info(tag, " thread=", t, " message=", i, " end");
            }
        });
    }
    threads.clear();

    int whole_lines = 0;
    for (const auto& entry : std::filesystem::directory_iterator(Utils::getPath("Logs"))) {
        std::ifstream file(entry.path());
        for (std::string line; std::getline(file, line);) {
            if (line.find(tag) == std::string::npos) {
                continue;
            }
            EXPECT_EQ(line.find(tag), line.rfind(tag)) << line;
            EXPECT_TRUE(line.ends_with(" end")) << line;
            ++whole_lines;
        }
    }

    EXPECT_EQ(whole_lines, THREADS * MESSAGES);
}
