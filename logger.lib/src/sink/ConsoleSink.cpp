#include "sink/ConsoleSink.h"



void ConsoleSink::openFlush() {}
void ConsoleSink::closeFlush() {}


void ConsoleSink::flush(const std::shared_ptr<Log>& log) {
    ColorPair color = ColorLevel::get(log->getLevel());

    std::string finalMsg = std::format(
        "{}{}{}{}\n",
        color.bg, color.fg,
        log->text(),
        ColorLevel::reset()
    );
    std::cout << finalMsg << std::flush; // una scrittura sola: le righe non si mescolano
}