#include "Logger.h"

std::unique_ptr<Logger> Logger::_instance = nullptr;
std::once_flag Logger::_initFlag;


Logger::Logger()
    : _acceptingLogs(true),
    _worker([this] { this->run(); }) {
}

/*
Logger::~Logger() {
    _acceptingLogs.store(false, std::memory_order_relaxed); 
    _queueMessage.push(nullptr);
    
    if (_worker.joinable()) {
        _worker.join();
    }
}
*/

Logger::~Logger() {
    // stop accepting logs
    _acceptingLogs.store(false, std::memory_order_relaxed);
    _queueMessage.push(nullptr);

    // join logger worker
    if (_worker.joinable()) {
        _worker.join();
    }

    // shutdown sink workers (each has its own thread)
    {
        std::lock_guard<std::mutex> lock(_sinksMutex);
        for (auto& worker : _asyncSinks) {
            worker->shutdown();
        }
    }
}

void Logger::init() {
    std::call_once(_initFlag, [] {
        _instance.reset(new Logger());
        });
}


void Logger::shutdown() {
    if (_instance) {
        // Stop accepting new logs
        _instance->_acceptingLogs.store(false, std::memory_order_relaxed);
        
        // Signal worker thread to shutdown
        _instance->_queueMessage.push(nullptr);
        
        // Wait for main worker thread to finish
        if (_instance->_worker.joinable()) {
            _instance->_worker.join();
        }
        
        // Wait for all async sink workers to finish
        {
            std::lock_guard<std::mutex> lock(_instance->_sinksMutex);
            for (auto& worker : _instance->_asyncSinks) {
                worker->shutdown();
            }
        }
        
        // Now safe to reset instance
        _instance.reset(); 
    }
}


Logger& Logger::instance() {
    if (!_instance) {
        throw std::runtime_error("Logger::init() must be called before Logger::instance()");
    }
    return *_instance;
}


void Logger::logfInternal(LogLevel::Level level, 
                            const std::source_location& location, 
                            const std::string& formatted) 
{
    if (!_acceptingLogs.load(std::memory_order_relaxed)) {
        return; // ignore logs after destruction starts
    }

    int line = (int) location.line();
    std::string fileName = extractFileName(location.file_name());
    std::string functionName = extractSimpleFunctionName(location.function_name());
    std::string ts = LocalTimestamp::instance().now();
    std::shared_ptr<Log> logObj = std::make_shared<Log>(level, std::move(formatted), line, std::move(functionName), std::move(fileName), std::move(ts));
    _queueMessage.push(logObj);
}

std::string Logger::extractSimpleFunctionName(const char* fullName) {
    std::string fn(fullName);
    auto pos = fn.find_last_of(':');
    if (pos != std::string::npos && pos > 0 && fn[pos - 1] == ':') {
        return fn.substr(pos + 1);
    }
    return fn;
}

std::string Logger::extractFileName(const char* path) {
    std::string str(path);
    size_t pos = str.find_last_of("/\\");
    return (pos == std::string::npos) ? str : str.substr(pos + 1);
}



void Logger::run() {
    std::vector<std::shared_ptr<Log>> batch;
    batch.reserve(64);

    while (true) {
        std::shared_ptr<Log> logObj;

        // Wait for at least one log
        _queueMessage.waitAndPop(logObj);

        if (!logObj) {
            // Shutdown: process remaining logs in the queue
            while (_queueMessage.tryPop(logObj)) {
                if (!logObj) continue; // ignore extra nullptrs
                processLog(logObj);
            }
            break; // exit worker
        }

        // Start batch with first log
        batch.clear();
        batch.push_back(logObj);

        // Pull all available logs without blocking
        while (_queueMessage.tryPop(logObj)) {
            if (!logObj) continue; // ignore nullptrs mid-batch
            batch.push_back(logObj);
        }

        // Process batch immediately
        for (auto& entry : batch) {
            processLog(entry);
        }
    }
}





void Logger::processLog(const std::shared_ptr<Log>& logObj) {
    try {
        // Create local copies of sink vectors while holding lock
        std::vector<std::shared_ptr<ISink>> syncSinks;
        std::vector<std::unique_ptr<SinkWorker>> asyncSinks;
        
        {
            std::lock_guard<std::mutex> lock(_sinksMutex);
            syncSinks = _sinks;
            // Note: Can't copy unique_ptr, so we'll iterate directly with lock
            // But we need to be careful - let's iterate with lock held for safety
        }
        
        // Process synchronous sinks (using local copy)
        for (auto& sink : syncSinks) {
            sink->flush(logObj);
        }

        // Process asynchronous sinks (need lock for iteration)
        {
            std::lock_guard<std::mutex> lock(_sinksMutex);
            for (auto& worker : _asyncSinks) {
                worker->enqueue(logObj);
            }
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "Logger error: " << ex.what() << std::endl;
    }
}



void Logger::addSink(std::shared_ptr<ISink> sink, bool async, size_t batchSize) {
    if (!sink) return; // safety

    std::lock_guard<std::mutex> lock(_sinksMutex);
    if (async) {
        _asyncSinks.push_back(std::make_unique<SinkWorker>(std::move(sink), batchSize));
    }
    else {
        _sinks.push_back(std::move(sink));
    }
}