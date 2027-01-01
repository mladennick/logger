#include "Logger.h"
#include "sink/WebSocketSink.h"

#include <gtest/gtest.h>

#include <glaze/glaze.hpp>
#include <glaze/net/websocket_client.hpp>

#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace net_test {
struct Next {
    std::uint64_t lines = 0;
    std::uint64_t debug = 0;
};
struct Line {
    std::string at, level, text;
};
struct Batch {
    std::string run;
    std::uint64_t batch = 0;
    std::string tag;
    std::uint64_t skipped = 0;
    Next next;
    std::vector<Line> lines;
};
struct Ask {
    std::string token = {}, tag = {};
    bool debug = false;
    std::string run = {};
    Next next = {};
};
} // namespace net_test

namespace {

using namespace net_test;
using namespace std::chrono_literals;
using Level = LogLevel::Level;

void write(ISink& sink, std::string text, std::string tag = "a", Level level = Level::Info) {
    sink.flush(std::make_shared<Log>(level, std::move(text), 0, "", "", "2027-01-31 10:00:00.000", std::move(tag)));
}

class Client {
public:
    explicit Client(std::uint16_t port, std::string origin = {}) {
        socket_.on_open([this] { change([this] { open_ = true; }); });
        socket_.on_message([this](std::string_view text, glz::ws_opcode) {
            Batch batch;
            const bool bad = bool(glz::read_json(batch, text));
            change([&] { bad ? void(++bad_) : batches_.push_back(std::move(batch)); });
        });
        socket_.on_close([this](glz::ws_close_code, std::string_view why) {
            change([&] { closed_ = true; why_ = why; });
        });
        socket_.on_error([this](std::error_code) { change([this] { closed_ = true; }); });
        if (!origin.empty()) {
            (void)socket_.set_header("Origin", origin);
        }
        asio::post(*context_, [this, port] { socket_.connect("ws://127.0.0.1:" + std::to_string(port) + "/"); });
        thread_ = std::thread([this] { context_->run(); });
    }
    ~Client() {
        context_->stop();
        thread_.join();
    }
    bool opened() { return wait([this] { return open_ || closed_; }) && open_; }
    bool closed() { return wait([this] { return closed_; }); }
    std::string why() { const std::lock_guard lock(mutex_); return why_; }

    void send(std::string text) {
        asio::post(*context_, [this, text = std::move(text)] { socket_.send(text); });
    }
    void ask(const Ask& ask) { send(glz::write_json(ask).value()); }
    void ack(const Batch& batch) { send("{\"ack\":" + std::to_string(batch.batch) + "}"); }
    std::optional<Batch> next() {
        if (!wait([this] { return !batches_.empty() || bad_ > 0; })) {
            return std::nullopt;
        }
        const std::lock_guard lock(mutex_);
        if (batches_.empty()) {
            return std::nullopt;
        }
        Batch batch = std::move(batches_.front());
        batches_.pop_front();
        return batch;
    }
    // Conferma tutto finché ha `count` righe.
    std::vector<std::string> read(std::size_t count) {
        std::vector<std::string> all;
        while (all.size() < count) {
            const auto batch = next();
            if (!batch) {
                break;
            }
            for (const auto& line : batch->lines) {
                all.push_back(line.text);
            }
            ack(*batch);
        }
        return all;
    }

private:
    template <class F>
    void change(F f) {
        {
            const std::lock_guard lock(mutex_);
            f();
        }
        changed_.notify_all();
    }
    template <class P>
    bool wait(P done) {
        std::unique_lock lock(mutex_);
        return changed_.wait_for(lock, 10s, done);
    }

    std::shared_ptr<asio::io_context> context_ = std::make_shared<asio::io_context>();
    asio::executor_work_guard<asio::io_context::executor_type> work_ = asio::make_work_guard(*context_);
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Batch> batches_;
    int bad_ = 0;
    bool open_ = false;
    bool closed_ = false;
    std::string why_;
    glz::websocket_client socket_{context_};
    std::thread thread_;
};

std::vector<std::string> texts(const Batch& batch) {
    std::vector<std::string> all;
    for (const auto& line : batch.lines) {
        all.push_back(line.text);
    }
    return all;
}
using Texts = std::vector<std::string>;

} // namespace

TEST(WebSocketSinkTest, FirstTheLinesInMemoryThenTheNewOnes) {
    WebSocketSink sink({.every = 1ms});
    write(sink, "uno");
    write(sink, "due", "a", Level::Warn);
    write(sink, "tre", "a", Level::Critical);
    write(sink, "altrove", "b");
    Client client(sink.port());
    ASSERT_TRUE(client.opened());
    client.ask({.tag = "a"});
    const auto first = client.next();
    ASSERT_TRUE(first);
    EXPECT_EQ(texts(*first), (Texts{"uno", "due", "tre"}));
    EXPECT_EQ(first->lines[0].level, "info");
    EXPECT_EQ(first->lines[1].level, "warning");
    EXPECT_EQ(first->lines[2].level, "error");
    EXPECT_EQ(first->lines[0].at, "2027-01-31 10:00:00.000");
    EXPECT_EQ(first->tag, "a");
    EXPECT_EQ(first->skipped, 0u);
    client.ack(*first);
    write(sink, "quattro");
    const auto second = client.next();
    ASSERT_TRUE(second);
    EXPECT_EQ(texts(*second), Texts{"quattro"});

    client.ask({.tag = "b"}); // cambia etichetta sulla stessa connessione, senza conferma
    const auto other = client.next();
    ASSERT_TRUE(other);
    EXPECT_EQ(other->tag, "b");
    EXPECT_EQ(texts(*other), Texts{"altrove"});
}

TEST(WebSocketSinkTest, AnUnknownTagAnswersWithNothing) {
    WebSocketSink sink({});
    Client client(sink.port());
    ASSERT_TRUE(client.opened());
    client.ask({.tag = "mai vista"});
    const auto batch = client.next();
    ASSERT_TRUE(batch);
    EXPECT_TRUE(batch->lines.empty());
}

TEST(WebSocketSinkTest, ASlowClientSkipsLinesAndKnowsHowMany) {
    WebSocketSink sink({.keep = 1000, .every = 1ms});
    for (int i = 1; i <= 500; ++i) {
        write(sink, std::to_string(i));
    }
    Client client(sink.port());
    ASSERT_TRUE(client.opened());
    client.ask({.tag = "a"});
    const auto first = client.next();
    ASSERT_TRUE(first);
    ASSERT_EQ(first->lines.size(), 200u);
    for (int i = 501; i <= 2000; ++i) { // senza conferma non parte altro
        write(sink, std::to_string(i));
    }
    client.ack(*first);
    const auto second = client.next();
    ASSERT_TRUE(second);
    EXPECT_EQ(second->batch, first->batch + 1);
    EXPECT_EQ(second->skipped, 800u); // dalla 201 alla 1000
    EXPECT_EQ(second->lines.front().text, "1001");
    client.ack(*second);
    const auto rest = client.read(800);
    EXPECT_EQ(rest.size(), 800u);
    EXPECT_EQ(rest.back(), "2000");
}

TEST(WebSocketSinkTest, DebugOnlyOnRequestAndNeverInPlaceOfTheRest) {
    WebSocketSink sink({.keep = 10, .every = 1ms});
    write(sink, "importante");
    for (int i = 0; i < 100; ++i) {
        write(sink, "dettaglio vecchio", "a", Level::Debug);
    }
    Client client(sink.port());
    ASSERT_TRUE(client.opened());
    client.ask({.tag = "a"});
    auto batch = client.next();
    ASSERT_TRUE(batch);
    EXPECT_EQ(texts(*batch), Texts{"importante"});
    EXPECT_EQ(batch->skipped, 0u);

    client.ask({.tag = "a", .debug = true, .run = batch->run, .next = batch->next});
    batch = client.next();
    ASSERT_TRUE(batch);
    EXPECT_TRUE(batch->lines.empty()); // da adesso in poi
    write(sink, "x1", "a", Level::Debug); // prima della conferma: arrivano insieme
    write(sink, "x2");
    write(sink, "x3", "a", Level::Debug);
    client.ack(*batch);
    EXPECT_EQ(client.read(3), (Texts{"x1", "x2", "x3"}));
}

TEST(WebSocketSinkTest, AReconnectionContinuesAndARestartStartsOver) {
    std::optional<Batch> last;
    {
        WebSocketSink sink({.every = 1ms});
        write(sink, "uno");
        {
            Client client(sink.port());
            ASSERT_TRUE(client.opened());
            client.ask({.tag = "a"});
            last = client.next();
            ASSERT_TRUE(last);
        }
        write(sink, "due");
        Client again(sink.port());
        ASSERT_TRUE(again.opened());
        again.ask({.tag = "a", .run = last->run, .next = last->next});
        last = again.next();
        ASSERT_TRUE(last);
        EXPECT_EQ(texts(*last), Texts{"due"});
    }
    WebSocketSink restarted({});
    write(restarted, "nuova");
    Client client(restarted.port());
    ASSERT_TRUE(client.opened());
    client.ask({.tag = "a", .run = last->run, .next = last->next});
    const auto batch = client.next();
    ASSERT_TRUE(batch);
    EXPECT_EQ(texts(*batch), Texts{"nuova"});
    EXPECT_NE(batch->run, last->run);
}

TEST(WebSocketSinkTest, OnlyWhoIsAllowedReadsAndOnlyWhileItIs) {
    std::atomic<bool> valid{true};
    WebSocketSink sink({.every = 1ms, .allow = [&valid](std::string_view token, std::string_view tag) {
                            return valid && token == "buono" && tag == "a";
                        }});
    write(sink, "segreto", "b");
    for (const Ask& ask : {Ask{.tag = "a"}, Ask{.token = "falso", .tag = "a"}, Ask{.token = "buono", .tag = "b"}}) {
        Client client(sink.port());
        ASSERT_TRUE(client.opened());
        client.ask(ask);
        EXPECT_TRUE(client.closed());
        EXPECT_EQ(client.why(), "not allowed");
    }
    Client client(sink.port());
    ASSERT_TRUE(client.opened());
    client.ask({.token = "buono", .tag = "a"});
    const auto batch = client.next();
    ASSERT_TRUE(batch);
    client.ack(*batch);
    valid = false;
    EXPECT_TRUE(client.closed());
}

TEST(WebSocketSinkTest, WhoDoesNotAskOrConfirmInTimeIsClosed) {
    WebSocketSink sink({.every = 1ms, .enterWithin = 1ms, .ackWithin = 60s});
    Client silent(sink.port());
    EXPECT_TRUE(silent.closed());

    WebSocketSink other({.every = 1ms, .ackWithin = 1ms});
    Client lazy(other.port());
    ASSERT_TRUE(lazy.opened());
    lazy.ask({.tag = "a"});
    EXPECT_TRUE(lazy.next());
    EXPECT_TRUE(lazy.closed());
}

TEST(WebSocketSinkTest, ARequestThatIsNotOneIsRefused) {
    WebSocketSink sink({});
    Client client(sink.port());
    ASSERT_TRUE(client.opened());
    client.send("ciao");
    EXPECT_TRUE(client.closed());
    EXPECT_EQ(client.why(), "invalid request");
}

TEST(WebSocketSinkTest, APageOfAnotherHostIsRefused) {
    WebSocketSink sink({});
    Client stranger(sink.port(), "http://example.com");
    EXPECT_FALSE(stranger.opened());
    Client neighbour(sink.port(), "http://127.0.0.1:1"); // stesso computer, un'altra porta
    EXPECT_TRUE(neighbour.opened());
}

TEST(WebSocketSinkTest, TooManyClientsAreRefused) {
    WebSocketSink sink({.maxClients = 1});
    Client first(sink.port());
    ASSERT_TRUE(first.opened());
    Client second(sink.port());
    EXPECT_FALSE(second.opened());
}

TEST(WebSocketSinkTest, ABusyPortIsAnError) {
    WebSocketSink sink({});
    EXPECT_THROW(WebSocketSink({.port = sink.port()}), std::runtime_error);
    EXPECT_THROW(WebSocketSink({.address = "non un indirizzo"}), std::exception);
}

TEST(WebSocketSinkTest, WrongBytesAndLongLinesArriveAsGoodText) {
    WebSocketSink sink({});
    write(sink, "perch\xC3\xA9 \"\\\n\x01");
    write(sink, "rotto \xE9 \xC3");
    write(sink, "\xED\xA0\x80|\xF4\x90\x80\x80|\xE2\x82\xAC|\xF0\x9F\x98\x80");
    write(sink, std::string(10'000, 'x'));
    Client client(sink.port());
    ASSERT_TRUE(client.opened());
    client.ask({.tag = "a"});
    const auto batch = client.next();
    ASSERT_TRUE(batch);
    ASSERT_EQ(batch->lines.size(), 4u);
    EXPECT_EQ(batch->lines[0].text, "perch\xC3\xA9 \"\\\n?");
    EXPECT_EQ(batch->lines[1].text, "rotto ? ?");
    EXPECT_EQ(batch->lines[2].text, "???|????|\xE2\x82\xAC|\xF0\x9F\x98\x80");
    EXPECT_EQ(batch->lines[3].text, std::string(4000, 'x') + "...");
}

// Molti thread scrivono, un client legge, e il logger si chiude con qualcuno collegato.
TEST(WebSocketSinkTest, ManyThreadsAndAClosingWithClients) {
    for (int round = 0; round < 10; ++round) {
        Logger::init();
        auto sink = std::make_shared<WebSocketSink>(WebSocketSinkConfig{.keep = 5000, .every = 1ms});
        Logger::instance().addSink(sink, false, 1);
        const auto port = sink->port();
        sink.reset(); // adesso è del logger
        Client reader(port);
        Client idle(port);
        ASSERT_TRUE(reader.opened());
        reader.ask({.tag = "a"});
        {
            std::vector<std::jthread> writers;
            for (int t = 0; t < 4; ++t) {
                writers.emplace_back([] {
                    for (int i = 0; i < 1000; ++i) {
                        Logger::logTagged("a", std::source_location::current(), Level::Info, "riga");
                    }
                });
            }
        }
        EXPECT_EQ(reader.read(4000).size(), 4000u);
        Logger::shutdown();
        EXPECT_TRUE(reader.closed());
    }
}
