#include "../inc/Logger.h"
#include <iostream>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <cstdio>
#include <vector>
#include <windows.h>
#include <psapi.h>

namespace fs = std::filesystem;

Logger& Logger::Dlog() {
    static Logger instance;
    return instance;
}

Logger::Logger()
    : m_initialized(false) {
}

Logger::~Logger() {
    if (m_logFile.is_open()) {
        m_logFile.flush();
        m_logFile.close();
    }
}

void Logger::enableColorSupport() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) {
        return;
    }

    DWORD dwMode = 0;
    if (!GetConsoleMode(hOut, &dwMode)) {
        return;
    }

    dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, dwMode);
}

void Logger::init(const std::string& logDirectory) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_initialized) {
        return;
    }

    enableColorSupport();
    m_logDirectory = logDirectory;
    createLogDirectory();
    ensureLogFile();
    m_initialized = true;
}

void Logger::createLogDirectory() {
    if (!fs::exists(m_logDirectory)) {
        fs::create_directories(m_logDirectory);
    }
}

std::string Logger::getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);

    std::tm localTime;
    localtime_s(&localTime, &nowTime);

    std::ostringstream oss;
    oss << std::put_time(&localTime, "%Y%m%d_%H%M%S");
    return oss.str();
}

std::string Logger::getLogLevelString(LogLevel level) {
    switch (level) {
        case LogLevel::INFO:
            return "[INFO]";
        case LogLevel::WARN:
            return "[WARN]";
        case LogLevel::ERR:
            return "[ERROR]";
        default:
            return "[UNKNOWN]";
    }
}

std::string Logger::getLogLevelColor(LogLevel level) {
    switch (level) {
        case LogLevel::INFO:
            return "";
        case LogLevel::WARN:
            return "\033[33m";
        case LogLevel::ERR:
            return "\033[31m";
        default:
            return "";
    }
}

std::string Logger::formatMessage(const char* format, va_list args) {
    va_list argsCopy;
    va_copy(argsCopy, args);

    int length = vsnprintf(nullptr, 0, format, argsCopy) + 1;
    va_end(argsCopy);

    std::vector<char> buffer(length);
    vsnprintf(buffer.data(), length, format, args);

    return std::string(buffer.data());
}

void Logger::ensureLogFile() {
    auto now = std::chrono::system_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::hours>(now - m_lastFileCreation);

    if (!m_logFile.is_open() || duration.count() >= 2) {
        if (m_logFile.is_open()) {
            m_logFile.flush();
            m_logFile.close();
        }

        std::string timestamp = getCurrentTimestamp();
        m_currentLogFile = m_logDirectory + "/log_" + timestamp + ".txt";
        m_logFile.open(m_currentLogFile, std::ios::out | std::ios::app);
        m_lastFileCreation = now;
    }
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (!m_initialized) {
        std::cerr << "Logger not initialized!" << std::endl;
        return;
    }

    ensureLogFile();

    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    std::tm localTime;
    localtime_s(&localTime, &nowTime);

    std::ostringstream oss;
    oss << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S") << " "
        << getLogLevelString(level) << " " << message;

    std::string logMessage = oss.str();

    std::string color = getLogLevelColor(level);
    std::string reset = level != LogLevel::INFO ? "\033[0m" : "";

    if (level == LogLevel::ERR) {
        std::cerr << color << logMessage << reset << std::endl;
    }
    else {
        std::cout << color << logMessage << reset << std::endl;
    }

    m_logFile << logMessage << std::endl;
    m_logFile.flush();
}

void Logger::info(const char* format, ...) {
    va_list args;
    va_start(args, format);
    std::string message = formatMessage(format, args);
    va_end(args);

    log(LogLevel::INFO, message);
}

void Logger::warning(const char* format, ...) {
    va_list args;
    va_start(args, format);
    std::string message = formatMessage(format, args);
    va_end(args);

    log(LogLevel::WARN, message);
}

void Logger::error(const char* format, ...) {
    va_list args;
    va_start(args, format);
    std::string message = formatMessage(format, args);
    va_end(args);

    log(LogLevel::ERR, message);
}