#include "../../include/util/logger.h"
namespace core_logger
{
std::shared_ptr<spdlog::logger> Logger::_logger = nullptr;
std::mutex Logger::_mutex;
Logger::Logger()
{
}
void Logger::init_logger(const std::string& logger_name, const std::string& logger_file,
                         spdlog::level::level_enum logger_level)
{
    if (_logger == nullptr)
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_logger == nullptr)
        {
            // 设置全局自动刷新级别，当日志级别 ≥
            // logger_level时，spdlog会自动flush​
            spdlog::flush_on(logger_level);
            // 启用异步日志，即将日志信息放入队列，有后台线程消费并写入​
            // 初始化线程池​
            // 参数1：队列大小​
            // 参数2：线程数量​
            spdlog::init_thread_pool(32768, 1);
            if (logger_file == "stdout")
            {
                // 创建一个待颜色的输出到控制台的日志器​
                _logger = spdlog::stdout_color_mt(logger_name);
            }
            else
            {
                // 创建一个输出到指定文件的异步日志器​
                _logger = spdlog::basic_logger_mt<spdlog::async_factory>(logger_name, logger_file);
            }
            // 配置日志输出格式：​
            // %H:%M:%S 时分秒​
            // %n 日志器的名称​
            // %l:
            // 日志级别的名字info、error，%-7l：左对齐占7个字符​
            // %v: 日志消息正文​
            _logger->set_pattern("%H:%M:%S [%n][%-7l]%v");
            _logger->set_level(logger_level);
        }
    }
}
std::shared_ptr<spdlog::logger> Logger::getLogger()
{
    
    return _logger;
}
} // namespace core_logger