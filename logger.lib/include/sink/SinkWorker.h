#pragma once

#include "ISink.h"
#include "utils/SafeQueue.h"
#include <thread>
#include <vector>
#include <memory>

// Wrapper that runs a sink in its own worker thread
class SinkWorker {
public:
    explicit SinkWorker(std::shared_ptr<ISink> sink, size_t batchSize = 1);
    ~SinkWorker();

    // Enqueue a log message for asynchronous processing
    void enqueue(const std::shared_ptr<Log>& log);

    // Explicitly stop the worker (also called from destructor)
    void shutdown();

private:
    void run();
    void flushBatch();


    std::shared_ptr<ISink> _sink;
    SafeQueue<std::shared_ptr<Log>> _queue;

    // Variables for batching 
    size_t _batchSize;
    std::vector<std::shared_ptr<Log>> _batch;
    bool _isOpen;  // Track if sink is currently open

    std::thread _thread; // per ultimo: parte quando gli altri campi sono pronti
};
