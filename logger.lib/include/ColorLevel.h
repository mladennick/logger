#pragma once
#include "LogLevel.h"

struct ColorPair {
    const char* fg;  // Foreground
    const char* bg;  // Background
};

class ColorLevel {
public:
    static ColorPair get(LogLevel::Level level);
    static const char* reset(); // no constexpr
};