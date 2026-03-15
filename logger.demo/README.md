# Logger Demo

This demo application showcases the features of the logger library.

## Features Demonstrated

1. **Basic Logging** - All log levels (Debug, Info, Warn, Error, Exception, Critical)
2. **Format Strings** - Using C++20 `std::format` syntax with arguments
3. **Async Logging** - Asynchronous file logging with batching
4. **Error Handling** - Graceful handling of invalid format strings

## Usage

The demo:
- Adds a synchronous console sink (logs appear immediately with colors)
- Adds an asynchronous file sink (logs are batched and written to `logs/demo.log`)
- Demonstrates various logging scenarios
- Properly shuts down the logger

## Building

```bash
mkdir build
cd build
cmake ..
cmake --build .
```

## Running

```bash
./logger_demo
```

Or on Windows:
```bash
logger_demo.exe
```

Check the `logs/demo.log` file for the file output.
