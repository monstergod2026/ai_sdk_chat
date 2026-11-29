// logger.h
#pragma once
#include <memory>
#include <mutex>
#include <spdlog/async.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>
#include <string>
namespace logger_core {

class Logger {
public:
  static void init_logger(const std::string &logger_name,
                          const std::string &logger_file,
                          spdlog::level::level_enum logger_level);

  static std::shared_ptr<spdlog::logger> getLogger();

private:
  Logger();
  Logger(const Logger &) = delete;
  Logger &operator=(const Logger &) = delete;

  static std::shared_ptr<spdlog::logger> _logger;
  static std::mutex _mutex;
};
#define DBG(format, ...)                                                       \
  bite::Logger::getLogger()->debug(std::string("[{ : > 10s}:{ : < 4d}] ") +    \
                                       format,                                 \
                                   __FILE__, __LINE__, ##__VA_ARGS__)
#define INFO(format, ...)                                                      \
  bite::Logger::getLogger()->info(std::string("[{ : > 10s}:{ : < 4d}] ") +     \
                                      format,                                  \
                                  __FILE__, __LINE__, ##__VA_ARGS__)
#define WARN(format, ...)                                                      \
  bite::Logger::getLogger()->warn(std::string("[{ : > 10s}:{ : < 4d}] ") +     \
                                      format,                                  \
                                  __FILE__, __LINE__, ##__VA_ARGS__)
#define ERR(format, ...)                                                       \
  bite::Logger::getLogger()->error(std::string("[{ : > 10s}:{ : < 4d}] ") +    \
                                       format,                                 \
                                   __FILE__, __LINE__, ##__VA_ARGS__)
#define CRIT(format, ...)                                                      \
  bite::Logger::getLogger()->critical(std::string("[{ : > 10s}:{ : < 4d}] ") + \
                                          format,                              \
                                      __FILE__, __LINE__, ##__VA_ARGS__)

} // namespace logger_core
