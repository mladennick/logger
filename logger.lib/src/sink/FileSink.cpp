#include "sink/FileSink.h"
#include "sink/FileSystemHelper.h"
#include "utils/LocalTimestamp.h"
#include "LogLevel.h"
#include <format>
#include <iostream>
#include <filesystem>

FileSink::FileSink(const std::string& filePath, bool autoFlush)
    : _autoFlush(autoFlush) , _filePath(filePath)
{
    // Ensure parent directory exists
    auto dir = FileSystemHelper::parentDirectory(filePath);
    if (!dir.empty()) {
        FileSystemHelper::ensureDirectory(dir);
    }

    _file.open(filePath, std::ios::out | std::ios::app);
    if (!_file.is_open()) {
        throw std::runtime_error("Failed to open log file: " + filePath);
    }
    // File stays open for the lifetime of the FileSink

}

FileSink::~FileSink() {
    flushAll();
    if (_file.is_open()) _file.close();
}

void FileSink::openFlush() {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_file.is_open()) {
        _file.open(_filePath, std::ios::out | std::ios::app);
        if (!_file.is_open()) {
            throw std::runtime_error("Failed to open log file: " + _filePath);
        }
    }
}

void FileSink::closeFlush() {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_file.is_open()) _file.close();
}

void FileSink::flush(const std::shared_ptr<Log>& log) {
    if (!log) return;
    
    // Ensure file is open (should always be open, but check for safety)
    if (!_file.is_open()) {
        openFlush();
    }

    try {
        std::string finalMsg = std::format(
            "[{}] [{}] [{}:{}:{}] {}",
            log->getTimestamp(),
            LogLevel::toString(log->getLevel()),
            log->getFileName(),
            log->getFunctionName(),
            log->getLine(),
            log->getMessage()
        );

        {
            std::lock_guard<std::mutex> lock(_mutex);
            _file << finalMsg << '\n';  // use '\n' to avoid constant flush
            if (_autoFlush) _file.flush();
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "FileSink error: " << ex.what() << std::endl;
    }
}

void FileSink::flushAll() {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_file.is_open()) _file.flush();
}
