# C++20 Logger 

A modern, thread-safe, and modular logging library written in C++20. 
Built with Modern CMake and fully tested using GoogleTest.

## Features

* **C++20 Standard:** Leverages modern C++ features for clean and efficient code.
* **Thread-Safe:** Safe to use across multiple threads (e.g., in Actor Systems or multi-threaded architectures) thanks to an internal concurrent queue.
* **Multiple Sinks:** * `ConsoleSink`: Colorful and formatted output for the terminal.
  * `FileSink`: Robust file logging with filesystem helpers.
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