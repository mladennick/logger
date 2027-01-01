#include "Logger.h"
#include "sink/DailyFileSink.h"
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

TEST(LoggerTest, TheTagReachesTheSinksAndTheText) {
    struct TagSink : ISink {
        std::vector<std::string> tags, texts;
        void flush(const std::shared_ptr<Log>& log) override {
            tags.push_back(log->getTag());
            texts.push_back(log->text());
        }
        void openFlush() override {}
        void closeFlush() override {}
    };
    auto sink = std::make_shared<TagSink>();
    Logger::init();
    Logger::instance().addSink(sink, false, 1);
    Logger::logTagged("north", std::source_location{}, LogLevel::Level::Info, "con {etichetta}");
    Logger::log(std::source_location{}, LogLevel::Level::Info, "senza");
    Logger::shutdown();
    ASSERT_EQ(sink->tags, (std::vector<std::string>{"north", ""}));
    EXPECT_TRUE(sink->texts[0].ends_with("[INFO] [north] con {etichetta}")) << sink->texts[0];
    EXPECT_TRUE(sink->texts[1].ends_with("[INFO] senza")) << sink->texts[1];
}

TEST(DailyFileSinkTest, OneFileADayAndTheOldOnesGo) {
    const auto folder = std::filesystem::temp_directory_path() / "logger-daily-test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const auto touch = [&](const char* name) { std::ofstream(folder / name) << "x"; };
    touch("app-2001-01-01.log");   // vecchio: va via
    touch("app-2001-99-99.log");   // non è una data
    touch("app-settings01.log");   // non è suo
    touch("other-2001-01-01.log"); // non è suo
    {
        DailyFileSink sink(folder / "app.log", 30);
        const auto line = [&](const char* at, const char* text) {
            sink.flush(std::make_shared<Log>(LogLevel::Level::Info, text, 0, "", "", at));
        };
        EXPECT_FALSE(std::filesystem::exists(folder / "app-2001-01-01.log"));
        line("2999-01-01 23:59:59.000", "uno");
        line("2999-01-02 00:00:00.000", "due");
        line("2999-01-01 23:59:59.999", "tre"); // in ritardo: resta nel file nuovo
        line("2999-01-31 10:00:00.000", "quattro"); // trenta giorni: il primo resta
        EXPECT_TRUE(std::filesystem::exists(folder / "app-2999-01-01.log"));
        line("2999-02-01 10:00:00.000", "cinque"); // trentuno: il primo va via
    }
    EXPECT_FALSE(std::filesystem::exists(folder / "app-2999-01-01.log"));
    std::ifstream file(folder / "app-2999-01-02.log");
    std::string first, second;
    std::getline(file, first);
    std::getline(file, second);
    EXPECT_NE(first.find("due"), std::string::npos) << first;
    EXPECT_NE(second.find("tre"), std::string::npos) << second;
    for (const char* kept : {"app-2001-99-99.log", "app-settings01.log", "other-2001-01-01.log"}) {
        EXPECT_TRUE(std::filesystem::exists(folder / kept)) << kept;
    }
    file.close();
    std::filesystem::remove_all(folder);
}
