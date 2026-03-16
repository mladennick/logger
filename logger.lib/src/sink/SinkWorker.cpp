#include "sink/SinkWorker.h"
#include <iostream>


SinkWorker::SinkWorker(std::shared_ptr<ISink> sink, size_t batchSize)
    : _sink(std::move(sink)),
    _batchSize(batchSize),
    _thread([this] { run(); }),
    _isOpen(false)
{
    _batch.reserve(_batchSize > 1 ? _batchSize : 1);
}

SinkWorker::~SinkWorker() {
    shutdown();

}

void SinkWorker::enqueue(const std::shared_ptr<Log>& log) {
    _queue.push(log);
}

void SinkWorker::shutdown() {
    _queue.push(nullptr); // signal shutdown
    if (_thread.joinable()) {
        _thread.join();
    }
}

void SinkWorker::flushBatch() {
    // Ensure sink is open before flushing
    if (!_isOpen) {
        _sink->openFlush();
        _isOpen = true;
    }
    
    for (auto& logObj : _batch) {
        try {
            _sink->flush(logObj);
        }
        catch (const std::exception& ex) {
            std::cerr << "Sink error: " << ex.what() << std::endl;
        }
    }
    _batch.clear();
}

void SinkWorker::run() {
    std::shared_ptr<Log> logObj;
    while (true) {
        _queue.waitAndPop(logObj);
        if (!logObj)
        {
            // Flush remaining logs in batch
            if (!_batch.empty()) {
                flushBatch();
            }
            // Close sink on shutdown
            if (_isOpen) {
                _sink->closeFlush();
                _isOpen = false;
            }
            break; // shutdown signal
        }

        try {
            _batch.push_back(logObj);
            if (_batch.size() >= _batchSize)
            {
                flushBatch();
                // Note: We keep sink open between batches for efficiency
                // It will be closed on shutdown
            }
        }
        catch (const std::exception& ex) {
            std::cerr << "Sink error: " << ex.what() << std::endl;
        }
    }
}
