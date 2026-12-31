#include "Logger.h"
#include "sink/FileSink.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace {

struct MemorySink : ISink {
    std::vector<std::string> lines;
    void flush(const std::shared_ptr<Log>& log) override { lines.push_back(log->getMessage()); }
    void openFlush() override {}
    void closeFlush() override {}
};

} // namespace

// Il segnale di chiusura arriva quasi sempre in mezzo a un gruppo di messaggi.
TEST(LoggerTest, ShutdownWritesEverythingAndNeverHangs) {
    for (int round = 0; round < 500; ++round) {
        auto direct = std::make_shared<MemorySink>();
        auto worker = std::make_shared<MemorySink>();
        Logger::init();
        Logger::instance().addSink(direct, false, 1);
        Logger::instance().addSink(worker, true, 4);
        for (int i = 0; i < 5; ++i) {
            LOG(LogLevel::Level::Info, "riga");
        }
        Logger::shutdown();
        ASSERT_EQ(direct->lines.size(), 5u);
        ASSERT_EQ(worker->lines.size(), 5u);
    }
}

TEST(LoggerTest, ManyThreadsLoseNothing) {
    auto sink = std::make_shared<MemorySink>();
    Logger::init();
    Logger::instance().addSink(sink, false, 1);
    {
        std::vector<std::jthread> writers;
        for (int t = 0; t < 4; ++t) {
            writers.emplace_back([] {
                for (int i = 0; i < 1000; ++i) {
                    LOG(LogLevel::Level::Debug, "riga");
                }
            });
        }
    }
    Logger::shutdown();
    EXPECT_EQ(sink->lines.size(), 4000u);
}

TEST(LoggerTest, TheFileHasTheWholeLine) {
    const auto path = std::filesystem::temp_directory_path() / "logger-test" / "prova.log";
    std::filesystem::remove_all(path.parent_path());
    Logger::init();
    Logger::instance().addSink(std::make_shared<FileSink>(path.string()), false, 1);
    LOG(LogLevel::Level::Error, "con posizione");
    Logger::log(std::source_location{}, LogLevel::Level::Info, "senza posizione");
    Logger::shutdown();
    std::ifstream file(path);
    std::string first;
    std::string second;
    std::getline(file, first);
    std::getline(file, second);
    EXPECT_NE(first.find("[ERROR] [test_main.cpp:"), std::string::npos) << first;
    EXPECT_NE(second.find("[INFO] senza posizione"), std::string::npos) << second;
}
