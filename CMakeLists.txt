cmake_minimum_required(VERSION 3.14)

# Progetto personale: semplicemente "logger"
project(logger VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(logger.lib)

# Il sink di rete porta con sé glaze, asio e C++23: si compila solo se richiesto.
option(LOGGER_NET "Compila logger_net, con WebSocketSink" OFF)
if(LOGGER_NET)
    add_subdirectory(logger.net)
endif()

# Demo e test solo quando si compila il logger da solo, non dentro un altro progetto.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_subdirectory(logger.demo)
    enable_testing()
    add_subdirectory(logger.tests)
endif()
