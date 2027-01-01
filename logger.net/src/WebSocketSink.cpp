#include "sink/WebSocketSink.h"

#include <glaze/glaze.hpp>
#include <glaze/net/http_server.hpp>

#include <algorithm>
#include <atomic>
#include <deque>
#include <iostream>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <vector>

// Ogni sink ha un io_context e un thread solo. Le connessioni si toccano unicamente da lì; le righe
// sono protette da un mutex, tenuto solo per copiarle.

// ---- messaggi; fuori dal namespace anonimo perché glaze ne ricava i nomi dei campi
namespace logger_net {

// Da dove continuare. 0: dall'inizio di ciò che è in memoria; per il debug, da adesso.
struct Next {
    std::uint64_t lines = 0;
    std::uint64_t debug = 0;
};
struct Request {
    std::optional<std::uint64_t> ack = {}; // conferma di un gruppo; gli altri campi non contano
    std::string token = {};
    std::string tag = {};
    bool debug = false; // anche le righe di debug
    std::string run = {}; // quello dell'ultimo gruppo ricevuto: se il programma è ripartito, `next` non vale
    Next next = {};
};
struct Line {
    std::string at;
    std::string level;
    std::string text;
};
struct Batch {
    std::string run = {};
    std::uint64_t batch = 0;
    std::string tag = {};
    std::uint64_t skipped = 0;
    Next next = {};
    std::vector<Line> lines = {};
};

} // namespace logger_net

namespace {

using namespace logger_net;
using Connection = std::shared_ptr<glz::websocket_connection_interface>;
using Clock = std::chrono::steady_clock;

constexpr std::size_t maxLines = 200;        // per gruppo
constexpr std::size_t maxBytes = 256 * 1024; // per gruppo, circa
constexpr std::size_t maxText = 4000;        // una riga più lunga si tronca

// Un browser chiude la connessione se un testo non è UTF-8, e glaze scrive i caratteri di controllo
// così come sono, che in JSON non è valido: gli uni e gli altri diventano '?'.
std::string cleanText(const std::string& text) {
    std::string clean;
    clean.reserve(std::min(text.size(), maxText) + 3);
    for (std::size_t i = 0; i < text.size();) {
        const auto byte = static_cast<unsigned char>(text[i]);
        const bool control = byte < 0x20 && byte != '\n' && byte != '\t' && byte != '\r';
        const std::size_t length = control ? 0
                                   : byte < 0x80 ? 1
                                   : byte >= 0xC2 && byte < 0xE0 ? 2
                                   : byte >= 0xE0 && byte < 0xF0 ? 3
                                   : byte >= 0xF0 && byte < 0xF5 ? 4
                                                                 : 0;
        bool valid = length != 0 && i + length <= text.size();
        for (std::size_t k = 1; valid && k < length; ++k) {
            valid = (static_cast<unsigned char>(text[i + k]) & 0xC0) == 0x80;
        }
        if (valid && length > 2) { // forme troppo lunghe, surrogati, oltre U+10FFFF
            const auto second = static_cast<unsigned char>(text[i + 1]);
            valid = !(byte == 0xE0 && second < 0xA0) && !(byte == 0xED && second >= 0xA0) &&
                    !(byte == 0xF0 && second < 0x90) && !(byte == 0xF4 && second >= 0x90);
        }
        if (clean.size() + (valid ? length : 1) > maxText) {
            clean += "...";
            break;
        }
        if (valid) {
            clean.append(text, i, length);
            i += length;
        }
        else {
            clean += '?';
            ++i;
        }
    }
    return clean;
}

std::string levelName(LogLevel::Level level) {
    switch (level) {
    case LogLevel::Level::Debug:
        return "debug";
    case LogLevel::Level::Info:
        return "info";
    case LogLevel::Level::Warn:
        return "warning";
    default:
        return "error";
    }
}

// Il nome del computer in "http://host:porta" e in "host:porta".
std::string_view hostName(std::string_view text) {
    if (const auto scheme = text.find("://"); scheme != std::string_view::npos) {
        text.remove_prefix(scheme + 3);
    }
    if (text.starts_with('[')) { // IPv6
        return text.substr(0, text.find(']') + 1);
    }
    return text.substr(0, text.find(':'));
}
// Una pagina può stare su un'altra porta, non su un altro computer. Chi non è un browser non dice
// da dove viene.
bool sameHost(const glz::request& request) {
    const auto origin = request.headers.find("origin");
    if (origin == request.headers.end()) {
        return true;
    }
    const auto host = request.headers.find("host");
    return host != request.headers.end() && hostName(origin->second) == hostName(host->second);
}

// Le ultime righe di un tipo. Il numero di una riga è la sua posizione da quando il sink esiste.
struct Ring {
    struct Entry {
        std::uint64_t order;
        Line line;
    };
    std::deque<Entry> entries;
    std::uint64_t first = 1; // il numero della prima rimasta

    std::uint64_t end() const { return first + entries.size(); }
    void add(Entry entry, std::size_t keep) {
        entries.push_back(std::move(entry));
        if (entries.size() > keep) {
            entries.pop_front();
            ++first;
        }
    }
};
struct Book {
    Ring lines;
    Ring debug; // a parte: il dettaglio non deve far uscire ciò che conta
};

} // namespace

struct WebSocketSink::Impl {
    struct Client {
        Connection connection = {};
        Clock::time_point opened = {};
        bool following = false;
        std::string token = {};
        std::string tag = {};
        bool debug = false;
        Next next = {};
        bool first = false;                 // non ha ancora avuto risposta
        std::uint64_t batch = 0;            // l'ultimo gruppo mandato
        std::optional<Clock::time_point> sent = {}; // vuoto: il gruppo è confermato
    };

    explicit Impl(WebSocketSinkConfig given)
        : config(std::move(given)), http(context, [](std::error_code, std::source_location) {}) {
        std::random_device random;
        run = std::to_string((static_cast<std::uint64_t>(random()) << 32) | random());
        http.max_request_body_size(1); // nessuna richiesta ha un corpo
        auto socket = std::make_shared<glz::websocket_server>();
        socket->set_max_message_size(4096);
        socket->on_validate([this](const glz::request& request) {
            return sameHost(request) && clients.size() < config.maxClients;
        });
        socket->on_open([this, weak = std::weak_ptr(socket)](const Connection& connection, const glz::request&) {
            const std::uint64_t id = ++lastClient;
            connection->set_user_data(std::make_shared<std::uint64_t>(id));
            clients[id] = {.connection = connection, .opened = Clock::now()};
            ++connected;
            if (const auto self = weak.lock()) {
                self->cleanup_expired_connections(); // glaze non toglie mai quelle finite
            }
        });
        socket->on_message([this](const Connection& connection, std::string_view text, glz::ws_opcode) {
            received(idOf(connection), text);
        });
        socket->on_close([this](const Connection& connection, glz::ws_close_code, std::string_view) {
            forget(idOf(connection));
        });
        http.websocket("/", std::move(socket));
        bind();
        http.start(0); // nessun thread suo
        check();
        thread = std::thread([this] { runNetwork(); });
    }

    ~Impl() {
        context->stop();
        thread.join();
        http.stop();
        for (const auto& [id, client] : clients) {
            client.connection->force_close();
        }
        clients.clear();
        // Ciò che era già pronto finisce qui, senza aspettare la rete.
        closing = true;
        context->restart();
        for (int i = 0; i < 10'000; ++i) {
            try {
                if (context->poll_one() == 0) {
                    break;
                }
            }
            catch (const std::exception&) {
            }
        }
        for (const auto& [id, client] : clients) {
            client.connection->force_close();
        }
        context->stop();
    }

    void bind() {
        const auto refuse = [this] {
            throw std::runtime_error("log port not available: " + config.address + ":" + std::to_string(config.port));
        };
#ifdef _WIN32
        // glaze apre la porta con SO_REUSEADDR, che su Windows lascia entrare due programmi.
        try {
            asio::io_context probe;
            const asio::ip::tcp::acceptor acceptor(probe, {asio::ip::make_address(config.address), config.port}, false);
        }
        catch (const std::exception&) {
            refuse();
        }
#endif
        http.bind(config.address, config.port);
        asio::error_code error;
        port = http.port(error);
        if (error || port == 0) {
            refuse();
        }
    }

    void runNetwork() {
        while (!context->stopped()) {
            try {
                context->run();
            }
            catch (const std::exception& e) { // non nel log: ci girerebbe in tondo
                std::cerr << "WebSocketSink: " << e.what() << std::endl;
            }
        }
    }

    // ---- dal thread del logger

    void add(const Log& log) {
        const bool debug = log.getLevel() == LogLevel::Level::Debug;
        Line line{log.getTimestamp(), levelName(log.getLevel()), cleanText(log.getMessage())};
        {
            const std::lock_guard lock(mutex);
            Book& book = books[log.getTag()];
            (debug ? book.debug : book.lines).add({++order, std::move(line)}, config.keep);
        }
        // seq_cst, come `connected` all'ingresso: o chi entra trova già la riga, o qui si vede lui.
        if (connected.load() > 0 && !waking.exchange(true)) {
            asio::post(*context, [this] {
                wake.expires_after(config.every);
                wake.async_wait([this](std::error_code error) {
                    if (!error) {
                        waking = false; // prima di leggere: una riga che arriva adesso risveglia di nuovo
                        for (auto& [id, client] : clients) {
                            send(client);
                        }
                    }
                });
            });
        }
    }

    // ---- dal thread di rete

    static std::uint64_t idOf(const Connection& connection) {
        const auto data = std::static_pointer_cast<std::uint64_t>(connection->get_user_data());
        return data ? *data : 0;
    }
    void forget(std::uint64_t id) {
        if (clients.erase(id) != 0) {
            --connected;
        }
    }
    void drop(std::uint64_t id) {
        if (const auto found = clients.find(id); found != clients.end()) {
            const Connection connection = found->second.connection;
            connection->force_close(); // senza on_close
            forget(id);
        }
    }
    // Il motivo arriva al client; se non chiude lui, tra un secondo lo fa check().
    void refuse(std::uint64_t id, std::string_view why) {
        Client& client = clients.at(id);
        client.following = false;
        client.opened = Clock::time_point::min();
        client.connection->close(glz::ws_close_code::policy_violation, why);
    }
    bool allowed(const Client& client) const { return !config.allow || config.allow(client.token, client.tag); }

    void received(std::uint64_t id, std::string_view text) {
        const auto found = clients.find(id);
        if (closing || found == clients.end() || found->second.opened == Clock::time_point::min()) {
            return;
        }
        Client& client = found->second;
        Request request;
        if (glz::read<glz::opts{.error_on_unknown_keys = false}>(request, text)) {
            refuse(id, "invalid request");
            return;
        }
        if (request.ack) {
            if (client.sent && *request.ack == client.batch) {
                client.sent.reset();
                send(client); // ciò che si è accumulato nel frattempo
            }
            return;
        }
        client.token = std::move(request.token);
        client.tag = std::move(request.tag);
        client.debug = request.debug;
        if (!allowed(client)) {
            refuse(id, "not allowed");
            return;
        }
        client.next = request.run == run ? request.next : Next{};
        client.following = true;
        client.first = true;
        client.sent.reset(); // un gruppo di prima non serve più
        send(client);
    }

    void send(Client& client) {
        if (!client.following || client.sent) {
            return;
        }
        Batch batch{.run = run, .batch = client.batch + 1, .tag = client.tag, .next = client.next};

        {
            const std::lock_guard lock(mutex);
            const auto found = books.find(client.tag);
            static const Book empty;
            const Book& book = found == books.end() ? empty : found->second;
            const auto start = [&batch](const Ring& ring, std::uint64_t& next) {
                if (next < ring.first) {
                    batch.skipped += ring.first - next;
                    next = ring.first;
                }
                next = std::min(next, ring.end());
            };
            if (batch.next.lines == 0) {
                batch.next.lines = book.lines.first; // chi arriva adesso non ha perso niente
            }
            start(book.lines, batch.next.lines);
            if (!client.debug) {
                batch.next.debug = 0;
            }
            else if (batch.next.debug == 0) {
                batch.next.debug = book.debug.end();
            }
            else {
                start(book.debug, batch.next.debug);
            }
            const auto head = [](const Ring& ring, std::uint64_t next) {
                return next != 0 && next < ring.end() ? &ring.entries[next - ring.first] : nullptr;
            };
            std::size_t bytes = 0;
            while (true) { // le due serie, nell'ordine in cui sono state scritte
                const auto* line = head(book.lines, batch.next.lines);
                const auto* detail = head(book.debug, batch.next.debug);
                if (!line && !detail) {
                    break;
                }
                if (batch.lines.size() == maxLines || bytes > maxBytes) { // il resto parte alla conferma
                    break;
                }
                const bool takeLine = line && (!detail || line->order < detail->order);
                const auto* entry = takeLine ? line : detail;
                ++(takeLine ? batch.next.lines : batch.next.debug);
                bytes += entry->line.text.size() + 80;
                batch.lines.push_back(entry->line);
            }
        }
        if (batch.lines.empty() && batch.skipped == 0 && !client.first) {
            return;
        }
        std::string text;
        if (glz::write_json(batch, text)) {
            return;
        }
        client.first = false;
        client.next = batch.next;
        client.batch = batch.batch;
        client.sent = Clock::now();
        client.connection->send_text(text);
    }

    void check() {
        ticking.expires_after(std::chrono::seconds(1));
        ticking.async_wait([this](std::error_code error) {
            if (error) {
                return;
            }
            const auto now = Clock::now();
            std::vector<std::uint64_t> late;
            std::vector<std::uint64_t> revoked;
            for (const auto& [id, client] : clients) {
                const bool refused = client.opened == Clock::time_point::min();
                if (refused || (!client.following && now - client.opened > config.enterWithin) ||
                    (client.sent && now - *client.sent > config.ackWithin)) {
                    late.push_back(id);
                }
                else if (client.following && !allowed(client)) {
                    revoked.push_back(id);
                }
            }
            for (const auto id : late) {
                drop(id);
            }
            for (const auto id : revoked) {
                refuse(id, "not allowed");
            }
            check();
        });
    }

    const WebSocketSinkConfig config;
    std::string run;
    std::uint16_t port = 0;
    std::shared_ptr<asio::io_context> context = std::make_shared<asio::io_context>();
    asio::steady_timer wake{*context};
    asio::steady_timer ticking{*context};
    std::atomic<int> connected{0};
    std::atomic<bool> waking{false};

    std::mutex mutex; // books e order
    std::map<std::string, Book> books;
    std::uint64_t order = 0;

    // solo dal thread di rete, e dal distruttore quando è finito
    std::unordered_map<std::uint64_t, Client> clients;
    std::uint64_t lastClient = 0;
    bool closing = false;
    glz::http_server<false> http;
    std::thread thread;
};

WebSocketSink::WebSocketSink(WebSocketSinkConfig config) : _impl(std::make_unique<Impl>(std::move(config))) {}
WebSocketSink::~WebSocketSink() = default;

std::uint16_t WebSocketSink::port() const { return _impl->port; }

void WebSocketSink::flush(const std::shared_ptr<Log>& log) {
    if (log) {
        _impl->add(*log);
    }
}
