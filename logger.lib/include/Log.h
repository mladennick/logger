#pragma once
#include <string>
#include "LogLevel.h"
#include "utils/LocalTimestamp.h"

class Log
{
public:
	Log(LogLevel::Level level, std::string message, int line, std::string functionName, std::string  fileName, std::string timestamp, std::string tag = {});
	~Log();
	
	LogLevel::Level getLevel() const;
	std::string getMessage() const;
	int getLine() const;
	std::string getFileName() const;
	std::string getFunctionName() const;
	std::string getTimestamp() const;
	// A chi appartiene la riga, a scelta di chi scrive. Vuota se non l'ha detto.
	const std::string& getTag() const;
	// Riga completa: "[data] [livello] [file:funzione:riga] [etichetta] messaggio". Senza posizione se
	// la riga è 0, senza etichetta se è vuota.
	std::string text() const;
private:
	std::string _message;
	LogLevel::Level _level;
	int _line;
	std::string _fileName;
	std::string _functionName;
	std::string _timestamp;
	std::string _tag;
};

