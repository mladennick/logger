#include "ColorLevel.h"

namespace {
    // Foreground colors
    constexpr const char* FG_RESET = "\033[0m";
    constexpr const char* FG_RED = "\033[31m";
    constexpr const char* FG_GREEN = "\033[32m";
    constexpr const char* FG_YELLOW = "\033[33m";
    constexpr const char* FG_BLUE = "\033[34m";
    constexpr const char* FG_WHITE = "\033[37m";

    // Background colors
    constexpr const char* BG_RED = "\033[41m";
    constexpr const char* BG_GREEN = "\033[42m";
    constexpr const char* BG_YELLOW = "\033[43m";
    constexpr const char* BG_BLUE = "\033[44m";
    constexpr const char* BG_BLACK = "\033[40m";
    constexpr const char* BG_RESET = "\033[49m";
}

ColorPair ColorLevel::get(LogLevel::Level level) {
    switch (level) {
    case LogLevel::Level::Info:
        return { FG_WHITE, BG_BLACK };
    case LogLevel::Level::Warn:
        return { FG_YELLOW, BG_BLACK };
    case LogLevel::Level::Error:
        return { FG_BLUE, BG_RED };
    case LogLevel::Level::Debug:
        return { FG_GREEN, BG_BLACK };
    case LogLevel::Level::Exception:
        return { FG_RED, BG_BLACK };
    case LogLevel::Level::Critical:
        return { FG_WHITE, BG_RED };
    default:
        return { FG_WHITE, BG_BLACK };
    }
}

const char* ColorLevel::reset() {
    return FG_RESET;
}
