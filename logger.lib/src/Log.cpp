#include "Log.h"

#include <format>


Log::Log(LogLevel::Level level, std::string message, int line, std::string functionName, std::string  fileName, std::string timestamp)

	: _level(level), _message(std::move(message)), _line(line), _functionName(std::move(functionName)), _fileName(std::move(fileName)), _timestamp(std::move(timestamp))
{}


Log::~Log()
{
}

LogLevel::Level Log::getLevel() const
{
	return _level;
}
std::string Log::getMessage() const
{
	return _message;
}
int Log::getLine() const
{
	return _line;
}
std::string Log::getFileName() const
{
	return _fileName;
}

std::string Log::getFunctionName() const
{
	return _functionName;
}


std::string Log::getTimestamp() const
{
	return _timestamp;
}

std::string Log::text() const
{
	const std::string where = _line > 0 ? std::format(" [{}:{}:{}]", _fileName, _functionName, _line) : "";
	return std::format("[{}] [{}]{} {}", _timestamp, LogLevel::toString(_level), where, _message);
}
