#include "utils/LocalTimestamp.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <format>

#ifdef _WIN32
#define USE_LOCALTIME_S
#else
#define USE_LOCALTIME_R
#endif

LocalTimestamp& LocalTimestamp::instance() {
    static LocalTimestamp inst;
    return inst;
}

std::string LocalTimestamp::now() const {
    using namespace std::chrono;

    auto now = system_clock::now();
    auto time = system_clock::to_time_t(now);
    auto millis = duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000;

    struct tm timeinfo;
#ifdef _WIN32
    localtime_s(&timeinfo, &time);
#else
    localtime_r(&time, &timeinfo);
#endif

    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);
    return std::format("{}.{:03d}", buffer, millis);
}
