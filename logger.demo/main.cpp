#include "Logger.h"
#include "sink/ConsoleSink.h"
#include "sink/FileSink.h"
#include <thread>
#include <chrono>
#include <filesystem>
#include <iostream>

void demonstrateBasicLogging() {
    std::cout << "\n=== Basic Logging Demo ===\n" << std::endl;
    
    // Log at different levels
    LOG(LogLevel::Level::Debug, "This is a debug message");
    LOG(LogLevel::Level::Info, "Application started successfully");
    LOG(LogLevel::Level::Warn, "This is a warning message");
    LOG(LogLevel::Level::Error, "An error occurred");
    LOG(LogLevel::Level::Exception, "An exception was caught");
    LOG(LogLevel::Level::Critical, "Critical system failure detected!");
}

void demonstrateFormatStrings() {
    std::cout << "\n=== Format Strings Demo ===\n" << std::endl;
    
    // Log with format strings and arguments
    int userId = 12345;
    std::string username = "john_doe";
    double balance = 1234.56;
    
    LOG(LogLevel::Level::Info, "User {} (ID: {}) logged in", username, userId);
    LOG(LogLevel::Level::Info, "Account balance: ${:.2f}", balance);
    LOG(LogLevel::Level::Warn, "User {} attempted {} failed login attempts", username, 3);
    LOG(LogLevel::Level::Error, "Failed to process transaction for user {}: {}", userId, "Insufficient funds");
}

void demonstrateAsyncLogging() {
    std::cout << "\n=== Async Logging Demo ===\n" << std::endl;
    
    // Log multiple messages quickly to demonstrate async batching
    for (int i = 0; i < 10; ++i) {
        LOG(LogLevel::Level::Info, "Async log message #{}", i + 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    std::cout << "\n(Note: Async logs may appear in batches)\n" << std::endl;
}

void demonstrateErrorHandling() {
    std::cout << "\n=== Error Handling Demo ===\n" << std::endl;
    
    // This will trigger format error handling
    LOG(LogLevel::Level::Warn, "Invalid format: {invalid}", 42);
    LOG(LogLevel::Level::Info, "Normal message after format error");
}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "    Logger Library Demo Application" << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    // Initialize the logger
    Logger::init();
    
    // Add console sink (synchronous) - logs appear immediately
    auto consoleSink = std::make_shared<ConsoleSink>();
    Logger::instance().addSink(consoleSink, false, 1);
    
    std::cout << "✓ Console sink added (synchronous)\n" << std::endl;
    
    // Add file sink (asynchronous) - logs are batched and written asynchronously
    std::string logFilePath = "logs/demo.log";
    auto fileSink = std::make_shared<FileSink>(logFilePath, true);
    Logger::instance().addSink(fileSink, true, 5);  // Batch size of 5
    
    // Get absolute path for display
    std::filesystem::path absPath = std::filesystem::absolute(logFilePath);
    
    std::cout << "✓ File sink added (asynchronous, batch size: 5)\n" << std::endl;
    std::cout << "  Log file (relative): " << logFilePath << std::endl;
    std::cout << "  Log file (absolute): " << absPath.string() << "\n" << std::endl;
    
    // Run demonstrations
    demonstrateBasicLogging();
    demonstrateFormatStrings();
    demonstrateAsyncLogging();
    demonstrateErrorHandling();
    
    std::cout << "\n=== Demo Complete ===" << std::endl;
    std::cout << "Shutting down logger...\n" << std::endl;
    
    // Properly shutdown the logger (waits for all logs to be processed)
    Logger::shutdown();
    
    std::filesystem::path absPath = std::filesystem::absolute("logs/demo.log");
    std::cout << "Logger shutdown complete." << std::endl;
    std::cout << "Check the log file at: " << absPath.string() << std::endl;
    
    return 0;
}
