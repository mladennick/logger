#pragma once

#include "sink/ISink.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

struct WebSocketSinkConfig {
    std::string address = "127.0.0.1";
    std::uint16_t port = 0;      // 0: la sceglie il sistema, la dice port()
    std::size_t keep = 1000;     // righe tenute per ogni etichetta, a parte quelle di debug
    std::size_t maxClients = 16;
    std::chrono::milliseconds every{100};         // ogni quanto partono le righe nuove
    std::chrono::milliseconds enterWithin{5000};  // per mandare la prima richiesta
    std::chrono::milliseconds ackWithin{20000};   // per confermare un gruppo di righe
    // Dice se chi presenta questo token può leggere questa etichetta. La chiama il thread di rete a
    // ogni richiesta e poi ogni secondo: se risponde no la connessione si chiude. Deve essere veloce
    // e non scrivere nel log. Senza, legge chiunque raggiunga la porta.
    std::function<bool(std::string_view token, std::string_view tag)> allow = {};
};

// Manda le righe di log a chi si collega con un WebSocket, per esempio una pagina web.
//
// Tiene in memoria le ultime righe di ogni etichetta, così chi arriva dopo vede anche quelle di prima.
// Chi scrive nel log non aspetta mai la rete: ogni client riceve un gruppo di righe alla volta, e il
// successivo solo dopo aver confermato il precedente. Se è lento, le righe che intanto escono dalla
// memoria le salta, e il messaggio dice quante sono. Il protocollo è nel README.
//
// Il costruttore apre la porta, e lancia std::runtime_error se non può.
class WebSocketSink : public ISink {
public:
    explicit WebSocketSink(WebSocketSinkConfig config);
    ~WebSocketSink() override;

    std::uint16_t port() const;

    void flush(const std::shared_ptr<Log>& log) override;
    void openFlush() override {}
    void closeFlush() override {}

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};
