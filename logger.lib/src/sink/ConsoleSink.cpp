#include "sink/ConsoleSink.h"



void ConsoleSink::openFlush() {}
void ConsoleSink::closeFlush() {}


void ConsoleSink::flush(const std::shared_ptr<Log>& log) {
    ColorPair color = ColorLevel::get(log->getLevel());

    std::string finalMsg = std::format(
        "{}{}[{}] [{}] [{}:{}:{}] {}{}",
        color.bg, color.fg,
        log->getTimestamp(),
        LogLevel::toString(log->getLevel()),
        log->getFileName(),
        log->getFunctionName(),
        log->getLine(),
        log->getMessage(),
        ColorLevel::reset()
    );
    std::cout << finalMsg << std::endl;
}