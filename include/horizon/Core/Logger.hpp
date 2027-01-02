/**
 * @file Logger.hpp
 * @brief Thread-simple bounded diagnostic logger backing Horizon Studio's Console panel.
 */
#pragma once

#include <cstddef>
#include <deque>
#include <string>

namespace horizon
{
    /// @brief Severity classification for log messages.
    enum class LogLevel
    {
        Info,    ///< Informational status message.
        Warning, ///< Non-fatal warning requiring attention.
        Error,   ///< Error condition or failed operation.
        Debug    ///< Verbose diagnostic output.
    };

    /// @brief Single timestamped log record retained by Logger.
    struct LogEntry
    {
        LogLevel level = LogLevel::Info; ///< Message severity.
        std::string message;             ///< Message body text.
        std::string timestamp;           ///< Formatted local timestamp.
    };

    /// @brief Singleton ring-buffered logger forwarding messages to stdout and the Editor Console.
    class Logger
    {
    public:
        /// @brief Returns the global Logger singleton instance.
        static Logger& instance();

        /// @brief Appends a log entry with the specified severity.
        void log(LogLevel level, const std::string& message);
        /// @brief Logs an informational message.
        void info(const std::string& message);
        /// @brief Logs a warning message.
        void warn(const std::string& message);
        /// @brief Logs an error message.
        void error(const std::string& message);
        /// @brief Logs a debug message.
        void debug(const std::string& message);

        /// @brief Removes all retained log entries.
        void clear();
        /// @brief Returns the retained deque of timestamped log entries.
        const std::deque<LogEntry>& getEntries() const noexcept;
        /// @brief Sets the maximum number of retained log entries.
        void setMaxEntries(std::size_t maxEntries) noexcept;
        /// @brief Enables or disables echoing log entries to standard output.
        void setConsoleOutputEnabled(bool enabled) noexcept;

    private:
        Logger() = default;

        std::deque<LogEntry> entries;
        std::size_t maxEntryCount = 250;
        bool consoleOutput = true;
    };
}
