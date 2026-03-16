#pragma once

#include "ISink.h"
#include "ColorLevel.h"
#include "utils/LocalTimestamp.h"
#include <iostream>
#include <sstream>
#include <format>

class ConsoleSink : public ISink {

public:
    void flush(const std::shared_ptr<Log>& log) override;

    void openFlush() override;
    void closeFlush() override;
};
