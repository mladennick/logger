#pragma once

#include <atomic>
#include <condition_variable>
#include <format>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>
#include <source_location>
#include <iostream>
#include <sstream>

#include "utils/SafeQueue.h"
#include "LogLevel.h"
#include "ColorLevel.h"
#include "utils/LocalTimestamp.h"
#include "Log.h"
#include "sink/SinkWorker.h"
#include "sink/ISink.h"

#define LOG(level, format_str,  ...) \
    Logger::log(std::source_location::current(),level,format_str,##__VA_ARGS__)



class Logger {
public:
    static void init();
    static Logger& instance();
    static void shutdown();
   

    template <typename... Args>
    static void log(const std::source_location& location,
        LogLevel::Level level,
        const std::string& formatStr,
        Args&&... args
        )
    {
        std::string formatted;

        if constexpr (sizeof...(Args) == 0) {
            // No arguments � just copy formatStr (no formatting needed)
            formatted = formatStr;
        }
        else {
            // Format with arguments
            try {
                formatted = std::vformat(formatStr, std::make_format_args(args...));
            }
            catch (const std::format_error& ex) {
                // Fallback: use format string with error message
                formatted = "[FORMAT ERROR: " + std::string(ex.what()) + "] " + formatStr;
            }
        }
        
        instance().logfInternal(level, location, formatted);
    }

    // Una riga già pronta con la sua etichetta: un sottosistema, una macchina, una richiesta.
    static void logTagged(std::string tag, const std::source_location& location,
        LogLevel::Level level, const std::string& message)
    {
        instance().logfInternal(level, location, message, std::move(tag));
    }
    
  
    void addSink(std::shared_ptr<ISink> sink, bool async, size_t batchSize);

    ~Logger();

private:
    Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void logfInternal(LogLevel::Level level,
        const std::source_location& location,
        const std::string& formattedMessage,
        std::string tag = {});


    void run();
    void processLog(const std::shared_ptr<Log>& logObj);

    static std::string extractSimpleFunctionName(const char* fullName);
    static std::string extractFileName(const char* path);

    static std::unique_ptr<Logger> _instance;
    static std::mutex _initMutex;


    std::atomic<bool> _acceptingLogs;

    SafeQueue<std::shared_ptr<Log>> _queueMessage;

    std::mutex _sinksMutex;                                    // protects sink vectors
    std::vector<std::shared_ptr<ISink>> _sinks;              // sync sinks
    std::vector<std::unique_ptr<SinkWorker>> _asyncSinks;    // async sinks

    std::thread _worker; // per ultimo: parte quando gli altri campi sono pronti
};



