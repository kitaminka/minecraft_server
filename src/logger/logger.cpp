#include "logger/logger.hpp"

#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

using namespace logger;

Logger& Logger::instance() {
  static Logger logger;
  return logger;
}

void Logger::log(LogLevel level, std::string_view message) {
  if (!debug_log && level == LogLevel::DEBUG)
    return;
  auto line = std::format("[{}] {}", level_to_str(level), message);
  {
    std::lock_guard<std::mutex> lock(mutex);
    buffer.push_back(std::move(line));
  }
  cv.notify_one();
}

std::string_view Logger::level_to_str(LogLevel level) {
  switch (level) {
  case LogLevel::DEBUG:
    return "DEBUG";
  case LogLevel::INFO:
    return "INFO";
  case LogLevel::ERROR:
    return "ERROR";
  }
}

void Logger::start(bool debug_log) {
  if (worker.joinable()) {
    logger::error("Logger: Worker already running");
    return;
  }

  this->debug_log = debug_log;
  file = std::ofstream(std::filesystem::read_symlink("/proc/self/exe").parent_path() / LOG_FILE);
  worker = std::jthread([this](std::stop_token token) { worker_loop(token); });
}

void Logger::stop() {
  worker = {};
  if (file.is_open()) {
    file.flush();
    file.close();
  }
}

void Logger::worker_loop(std::stop_token stop_token) {
  while (true) {
    std::vector<std::string> batch;
    {
      std::unique_lock<std::mutex> lock(mutex);
      cv.wait(lock, stop_token, [this]() { return !buffer.empty(); });
      if (buffer.empty() && stop_token.stop_requested()) {
        break;
      }
      batch.swap(buffer);
    }

    for (const auto& line : batch) {
      std::cout << line << "\n";
      file << line << "\n";
    }

    std::cout.flush();
    file.flush();
  }
}

void logger::start_logger(bool debug_log) { Logger::instance().start(debug_log); }
