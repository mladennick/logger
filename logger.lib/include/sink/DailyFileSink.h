#pragma once
#include "FileSink.h"

#include <filesystem>
#include <memory>
#include <string>

// Un file al giorno: da "log/app.log" nascono "log/app-2027-01-31.log" e così via. Il giorno è quello
// della riga. Quando comincia un file nuovo cancella quelli suoi più vecchi di `keepDays` giorni; con
// 0 non cancella niente. Non tocca i file che non hanno un nome di quella forma.
class DailyFileSink : public ISink {
public:
    explicit DailyFileSink(std::filesystem::path path, int keepDays = 30);

    void flush(const std::shared_ptr<Log>& log) override;
    void openFlush() override {}
    void closeFlush() override {}

private:
    void open(const std::string& day);
    void removeOld(const std::string& today) const;

    std::filesystem::path _path;
    int _keepDays;
    std::string _day;
    std::unique_ptr<FileSink> _file;
};
