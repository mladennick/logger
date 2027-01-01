# C++20 Logger 

A modern, thread-safe, and modular logging library written in C++20. 
Built with Modern CMake and fully tested using GoogleTest.

## Features

* **C++20 Standard:** Leverages modern C++ features for clean and efficient code.
* **Thread-Safe:** Safe to use across multiple threads (e.g., in Actor Systems or multi-threaded architectures) thanks to an internal concurrent queue.
* **Multiple Sinks:** * `ConsoleSink`: Colorful and formatted output for the terminal.
  * `FileSink`: Robust file logging with filesystem helpers.
  * `DailyFileSink`: One file per day; files older than the given number of days are removed.
  * `WebSocketSink` (optional): Streams the log to web pages and other clients.
* **Tags:** `Logger::logTagged("north", ...)` marks a line with the subsystem it belongs to.
* **Modern CMake:** Easy to integrate into any existing project using `add_subdirectory()` or `FetchContent`.
* **Unit Tested:** Includes a comprehensive test suite using GoogleTest.

## Getting Started

### Prerequisites
* A C++20 compatible compiler (MSVC, GCC, or Clang)
* CMake (3.14 or higher)

### Build the Project (Demo & Tests)

Clone the repository and build it using CMake:

```bash
git clone 
cd 
cmake -B build
cmake --build build --config Release
```

## Streaming the log over WebSocket

`WebSocketSink` lives in a separate library, `logger_net`, so the core keeps depending on the standard
library only. It needs C++23, [glaze](https://github.com/stephenberry/glaze) and standalone
[asio](https://think-async.com/Asio/). Turn it on with `-DLOGGER_NET=ON`, then link `logger::net`.

```cpp
#include "sink/WebSocketSink.h"

auto stream = std::make_shared<WebSocketSink>(WebSocketSinkConfig{
    .address = "127.0.0.1",
    .port = 8091,
    .keep = 1000, // lines kept in memory for each tag
    .allow = [](std::string_view token, std::string_view tag) { return check(token, tag); }});
Logger::instance().addSink(stream, false, 1);
```

* The port is opened by the constructor, which throws `std::runtime_error` if it cannot.
* **Without `allow`, anyone who can reach the port can read the log.** There is no TLS: to leave the
  local machine, put it behind a proxy that has it.
* Writing to the log never waits for the network. A slow client skips lines and is told how many.
* Pages served by another host are refused (`Origin` header); another port on the same host is fine.

### Protocol

Text messages with JSON, on path `/`. The client asks for a tag, and can ask again at any time:

```json
{ "token": "...", "tag": "north", "debug": false, "run": "", "next": { "lines": 0, "debug": 0 } }
```

The sink answers at once, even with no lines, then sends new ones as they arrive:

```json
{ "run": "8123", "batch": 1, "tag": "north", "skipped": 0, "next": { "lines": 42, "debug": 0 },
  "lines": [ { "at": "2027-01-31 10:15:02.123", "level": "info", "text": "started" } ] }
```

The client must confirm each batch with `{ "ack": 1 }`: the next one leaves only then. After a
reconnection, send back the last `run` and `next` to continue from there; if the program was restarted
`run` differs and the sink starts over. `level` is `debug`, `info`, `warning` or `error`. Debug lines are
kept apart, arrive only when `debug` is true, and only from that moment on.
