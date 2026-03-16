#include "sink/FileSystemHelper.h"

#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

bool FileSystemHelper::ensureDirectory(const std::string& path) {
    if (path.empty()) return false;
    try {
        return fs::exists(path) || fs::create_directories(path);
    }
    catch (...) {
        return false;
    }
}

bool FileSystemHelper::fileExists(const std::string& path) {
    try {
        return fs::is_regular_file(path);
    }
    catch (...) {
        return false;
    }
}

std::uintmax_t FileSystemHelper::fileSize(const std::string& path) {
    try {
        return fs::file_size(path);
    }
    catch (...) {
        return 0;
    }
}

bool FileSystemHelper::deleteFile(const std::string& path) {
    try {
        return fs::remove(path);
    }
    catch (...) {
        return false;
    }
}

bool FileSystemHelper::renameFile(const std::string& from, const std::string& to) {
    try {
        fs::rename(from, to);
        return true;
    }
    catch (...) {
        return false;
    }
}

std::string FileSystemHelper::parentDirectory(const std::string& filePath) {
    try {
        return fs::path(filePath).parent_path().string();
    }
    catch (...) {
        return {};
    }
}

std::uintmax_t FileSystemHelper::availableSpace(const std::string& path) {
    try {
        auto spaceInfo = fs::space(path);
        return spaceInfo.available;
    }
    catch (...) {
        return 0;
    }
}
