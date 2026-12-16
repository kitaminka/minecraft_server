#pragma once

#include <condition_variable>
#include <format>
#include <fstream>
#include <mutex>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace logger {
enum class LogLevel { DEBUG, INFO, ERROR };

class Logger {
public:
  static Logger& instance();

  void start(bool debug_log);
  void stop();
  void log(LogLevel level, std::string_view message);

private:
  static constexpr std::string_view LOG_FILE = "latest.log";

  bool debug_log{false};

  std::string_view level_to_str(LogLevel level);

  void worker_loop(std::stop_token stop_token);

  std::mutex mutex;
  std::condition_variable_any cv;

  std::vector<std::string> buffer;
  std::ofstream file;

  std::jthread worker;
};

void start_logger(bool debug_log);

template <typename... Args> void debug(std::format_string<Args...> fmt, Args&&... args) {
  Logger::instance().log(LogLevel::DEBUG, std::format(fmt, std::forward<Args>(args)...));
}

template <typename... Args> void info(std::format_string<Args...> fmt, Args&&... args) {
  Logger::instance().log(LogLevel::INFO, std::format(fmt, std::forward<Args>(args)...));
}

template <typename... Args> void error(std::format_string<Args...> fmt, Args&&... args) {
  Logger::instance().log(LogLevel::ERROR, std::format(fmt, std::forward<Args>(args)...));
}
}
