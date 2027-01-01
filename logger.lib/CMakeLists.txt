add_library(logger STATIC 
    src/Logger.cpp
    src/Log.cpp
    src/LogLevel.cpp
    src/ColorLevel.cpp
    src/utils/LocalTimestamp.cpp
    src/sink/ConsoleSink.cpp
    src/sink/FileSink.cpp
    src/sink/DailyFileSink.cpp
    src/sink/SinkWorker.cpp
    src/sink/FileSystemHelper.cpp
)

add_library(logger::logger ALIAS logger)

target_include_directories(logger PUBLIC 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

# Se usi i thread (std::mutex, ecc) scommenta queste due righe:
find_package(Threads REQUIRED)
target_link_libraries(logger PRIVATE Threads::Threads)