#pragma once

#include <cstddef>
#include <deque>
#include <string>

namespace horizon
{
    enum class LogLevel
    {
        Info,
        Warning,
        Error,
        Debug
    };

    struct LogEntry
    {
        LogLevel level = LogLevel::Info;
        std::string message;
        std::string timestamp;
    };

    class Logger
    {
    public:
        static Logger& instance();

        void log(LogLevel level, const std::string& message);
        void info(const std::string& message);
        void warn(const std::string& message);
        void error(const std::string& message);
        void debug(const std::string& message);

        void clear();
        const std::deque<LogEntry>& getEntries() const noexcept;
        void setMaxEntries(std::size_t maxEntries) noexcept;
        void setConsoleOutputEnabled(bool enabled) noexcept;

    private:
        Logger() = default;

        std::deque<LogEntry> entries;
        std::size_t maxEntryCount = 250;
        bool consoleOutput = true;
    };
}
