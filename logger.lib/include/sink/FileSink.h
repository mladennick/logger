#pragma once
#include "ISink.h"
#include "Log.h"
#include <fstream>
#include <string>
#include <mutex>

class FileSink : public ISink {
public:
    explicit FileSink(const std::string& filePath, bool autoFlush = true);
    ~FileSink() override;

    // Called by SinkWorker
    void flush(const std::shared_ptr<Log>& log) override;

    // Optional: force flush all buffered data
    void flushAll();
    
    void openFlush();
    void closeFlush();

private:
    std::ofstream _file;
    std::mutex _mutex;
    bool _autoFlush;

    std::string _filePath;
};
