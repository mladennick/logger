#include "LogLevel.h"
#include <unordered_map>
#include <stdexcept>

const std::string& LogLevel::toString(LogLevel::Level level) {
    static const std::unordered_map<Level, std::string> levelToString = {
        { Level::Info, "INFO" },
        { Level::Debug, "DEBUG" },
        { Level::Warn, "WARN" },
        { Level::Exception, "EXCEPTION" },
        { Level::Error, "ERROR" },
        { Level::Critical, "CRITICAL" }
    };

    return levelToString.at(level);
}

LogLevel::Level LogLevel::fromString(const std::string& str) {
    static const std::unordered_map<std::string, Level> stringToLevel = {
        { "INFO", Level::Info },
        { "DEBUG", Level::Debug },
        { "WARN", Level::Warn },
        { "EXCEPTION", Level::Exception },
        { "ERROR", Level::Error },
        { "CRITICAL", Level::Critical }
    };

    auto it = stringToLevel.find(str);
    if (it != stringToLevel.end()) {
        return it->second;
    }

    throw std::invalid_argument("Invalid log level string: " + str);
}
