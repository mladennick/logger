#pragma once

#include <string>

class LocalTimestamp {
public:
    // Get the singleton instance
    static LocalTimestamp& instance();

    // Get current timestamp string
    std::string now() const;



private:
    LocalTimestamp() = default;
    ~LocalTimestamp() = default;

    LocalTimestamp(const LocalTimestamp&) = delete;
    LocalTimestamp& operator=(const LocalTimestamp&) = delete;
};
