#include "sink/DailyFileSink.h"
#include "utils/LocalTimestamp.h"

#include <chrono>
#include <optional>
#include <system_error>

namespace {

// "2027-01-31", oppure niente se non è una data.
std::optional<std::chrono::sys_days> parseDay(const std::string& text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        return std::nullopt;
    }
    int parts[3] = {0, 0, 0};
    int part = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (i == 4 || i == 7) {
            ++part;
        }
        else if (text[i] < '0' || text[i] > '9') {
            return std::nullopt;
        }
        else {
            parts[part] = parts[part] * 10 + (text[i] - '0');
        }
    }
    const std::chrono::year_month_day date{std::chrono::year(parts[0]),
        std::chrono::month(static_cast<unsigned>(parts[1])),
        std::chrono::day(static_cast<unsigned>(parts[2]))};
    return date.ok() ? std::optional(std::chrono::sys_days(date)) : std::nullopt;
}

} // namespace

DailyFileSink::DailyFileSink(std::filesystem::path path, int keepDays)
    : _path(std::move(path)), _keepDays(keepDays)
{
    // Subito, così una cartella sbagliata si scopre adesso e non alla prima riga.
    open(LocalTimestamp::instance().now().substr(0, 10));
}

void DailyFileSink::flush(const std::shared_ptr<Log>& log) {
    if (!log) return;
    const std::string day = log->getTimestamp().substr(0, 10);
    if (day > _day) { // una riga di ieri arrivata adesso resta nel file di oggi
        open(day);
    }
    _file->flush(log);
}

void DailyFileSink::open(const std::string& day) {
    const auto name = _path.stem().string() + "-" + day + _path.extension().string();
    _file = std::make_unique<FileSink>((_path.parent_path() / name).string());
    _day = day;
    removeOld(day);
}

void DailyFileSink::removeOld(const std::string& today) const {
    const auto now = parseDay(today);
    if (_keepDays <= 0 || !now) {
        return;
    }
    const std::string start = _path.stem().string() + "-";
    const std::string end = _path.extension().string();
    const auto folder = _path.parent_path().empty() ? std::filesystem::path(".") : _path.parent_path();
    std::error_code error;
    for (std::filesystem::directory_iterator entry(folder, error), last; !error && entry != last;
         entry.increment(error)) {
        const std::string name = entry->path().filename().string();
        if (name.size() != start.size() + 10 + end.size() || !name.starts_with(start) || !name.ends_with(end)) {
            continue;
        }
        const auto day = parseDay(name.substr(start.size(), 10));
        if (day && *now - *day > std::chrono::days(_keepDays)) {
            std::error_code ignored; // un file aperto da altri resta: ci riprova domani
            std::filesystem::remove(entry->path(), ignored);
        }
    }
}
