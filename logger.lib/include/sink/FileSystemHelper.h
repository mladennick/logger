#pragma once
#include <string>
#include <cstdint>

class FileSystemHelper {
public:
    static bool ensureDirectory(const std::string& path);
    static bool fileExists(const std::string& path);
    static std::uintmax_t fileSize(const std::string& path);
    static bool deleteFile(const std::string& path);
    static bool renameFile(const std::string& from, const std::string& to);
    static std::string parentDirectory(const std::string& filePath);
    static std::uintmax_t availableSpace(const std::string& path);
};
