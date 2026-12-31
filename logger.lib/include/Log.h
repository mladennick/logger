#pragma once
#include <string>
#include "LogLevel.h"
#include "utils/LocalTimestamp.h"

class Log
{
public:
	Log(LogLevel::Level level, std::string message, int line, std::string functionName, std::string  fileName, std::string timestamp);
	~Log();
	
	LogLevel::Level getLevel() const;
	std::string getMessage() const;
	int getLine() const;
	std::string getFileName() const;
	std::string getFunctionName() const;
	std::string getTimestamp() const;
	// Riga completa: "[data] [livello] [file:funzione:riga] messaggio". Senza posizione se la riga è 0.
	std::string text() const;
private:
	std::string _message;
	LogLevel::Level _level;
	int _line;
	std::string _fileName;
	std::string _functionName;
	std::string _timestamp;
};

