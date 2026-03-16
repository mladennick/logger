#pragma once

#include <string>

class LogLevel {
public:
    enum class Level {
        Info,
        Debug,
        Warn,
        Error,
        Exception,
        Critical
    };

    // Convert enum to string
    static const std::string& toString(Level level);

    // Convert string to enum (case-sensitive)
    static Level fromString(const std::string& str);
};
