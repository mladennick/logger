#pragma once

#include <memory>
#include "Log.h"

// Base interface for all sinks
class ISink {
public:
    virtual ~ISink() = default;

    
    virtual void flush(const std::shared_ptr<Log>& log) = 0;

    virtual void openFlush() = 0;
    virtual void closeFlush() = 0;


};
