#include "horizon/Core/Logger.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <iostream>

namespace horizon
{
    namespace
    {
        std::string currentTimestamp()
        {
            const auto now = std::chrono::system_clock::now();
            const std::time_t t = std::chrono::system_clock::to_time_t(now);
            std::tm localTm{};
#ifdef _WIN32
            localtime_s(&localTm, &t);
#else
            localtime_r(&t, &localTm);
#endif
            char buffer[16]{};
            std::snprintf(
                buffer,
                sizeof(buffer),
                "%02d:%02d:%02d",
                localTm.tm_hour,
                localTm.tm_min,
                localTm.tm_sec
            );
            return buffer;
        }

        const char* levelLabel(LogLevel level) noexcept
        {
            switch (level)
            {
            case LogLevel::Info: return "INFO";
            case LogLevel::Warning: return "WARN";
            case LogLevel::Error: return "ERROR";
            case LogLevel::Debug: return "DEBUG";
            }
            return "INFO";
        }
    }

    Logger& Logger::instance()
    {
        static Logger logger;
        return logger;
    }

    void Logger::log(LogLevel level, const std::string& message)
    {
        LogEntry entry;
        entry.level = level;
        entry.message = message;
        entry.timestamp = currentTimestamp();

        if (consoleOutput)
        {
            std::ostream& stream =
                (level == LogLevel::Error) ? std::cerr : std::cout;
            stream << "[" << entry.timestamp << "] ["
                   << levelLabel(level) << "] "
                   << message << '\n';
        }

        entries.push_back(std::move(entry));
        while (entries.size() > maxEntryCount)
        {
            entries.pop_front();
        }
    }

    void Logger::info(const std::string& message)
    {
        log(LogLevel::Info, message);
    }

    void Logger::warn(const std::string& message)
    {
        log(LogLevel::Warning, message);
    }

    void Logger::error(const std::string& message)
    {
        log(LogLevel::Error, message);
    }

    void Logger::debug(const std::string& message)
    {
        log(LogLevel::Debug, message);
    }

    void Logger::clear()
    {
        entries.clear();
    }

    const std::deque<LogEntry>& Logger::getEntries() const noexcept
    {
        return entries;
    }

    void Logger::setMaxEntries(std::size_t maxEntries) noexcept
    {
        maxEntryCount = maxEntries > 0 ? maxEntries : 1;
        while (entries.size() > maxEntryCount)
        {
            entries.pop_front();
        }
    }

    void Logger::setConsoleOutputEnabled(bool enabled) noexcept
    {
        consoleOutput = enabled;
    }
}
