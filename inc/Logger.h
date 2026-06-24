#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <fstream>
#include <mutex>
#include <chrono>
#include <ctime>
#include <cstdarg>

enum class LogLevel {
    INFO,
    WARN,
    ERR
};

class Logger {
public:
    static Logger& Dlog();

    void init(const std::string& logDirectory = "logs");
    void info(const char* format, ...);
    void warning(const char* format, ...);
    void error(const char* format, ...);

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

private:
    Logger();
    ~Logger();

    void enableColorSupport();
    void ensureLogFile();
    void createLogDirectory();
    std::string getCurrentTimestamp();
    std::string getLogLevelString(LogLevel level);
    std::string getLogLevelColor(LogLevel level);
    std::string formatMessage(const char* format, va_list args);
    void log(LogLevel level, const std::string& message);

    std::string m_logDirectory;
    std::string m_currentLogFile;
    std::ofstream m_logFile;
    std::chrono::system_clock::time_point m_lastFileCreation;
    std::mutex m_mutex;
    bool m_initialized;
};

#endif