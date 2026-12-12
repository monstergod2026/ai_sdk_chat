#include "chat_server.h"

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <gflags/gflags.h>
#include <thread>

DEFINE_string(host, "127.0.0.1", "HTTP 服务器监听地址");
DEFINE_int32(port, 8080, "HTTP 服务器端口");
DEFINE_string(www_root, "./www", "网页静态目录");
DEFINE_string(log_level, "INFO", "日志级别 DEBUG、INFO、WARN 或 ERROR");
DEFINE_double(temperature, 0.7, "模型温度，范围 0.0 到 1.0");
DEFINE_int32(max_tokens, 2048, "最大回复 token 数量");
DEFINE_string(sensenova_endpoint, "https://token.sensenova.cn", "商汤 API 地址");
DEFINE_string(ollama_endpoint, "http://127.0.0.1:11435", "Ollama 服务地址");
DEFINE_string(ollama_model_name, "qwen3.5:2b-q4_K_M", "Ollama 模型名");
DEFINE_string(ollama_model_desc, "通过 Ollama 接入的 Qwen 模型", "Ollama 模型描述");

namespace
{
volatile std::sig_atomic_t stopRequested = 0;

void handleSignal(int)
{
    stopRequested = 1;
}
} // namespace

int main(int argc, char* argv[]) try
{
    gflags::SetUsageMessage("AI 聊天服务器。可以通过 --flagfile=chat_server.conf 加载配置。");
    gflags::ParseCommandLineFlags(&argc, &argv, true);

    const std::map<std::string, spdlog::level::level_enum> logLevels{
        {"DEBUG", spdlog::level::debug},
        {"INFO", spdlog::level::info},
        {"WARN", spdlog::level::warn},
        {"ERROR", spdlog::level::err},
    };
    const auto logLevel = logLevels.find(FLAGS_log_level);
    core_logger::Logger::init_logger("chat_server", "stdout",
                                     logLevel == logLevels.end() ? spdlog::level::info : logLevel->second);
    if (logLevel == logLevels.end())
    {
        ERR("无效的日志级别 {}", FLAGS_log_level);
        return 1;
    }
    if (FLAGS_port <= 0 || FLAGS_port > 65535 ||
        !(FLAGS_temperature >= 0.0 && FLAGS_temperature <= 1.0) || FLAGS_max_tokens <= 0)
    {
        ERR("请检查端口、temperature 和 max_tokens");
        return 1;
    }

    core_chat_server::ServerConfig config;
    config.host = FLAGS_host;
    config.port = FLAGS_port;
    config.www_root = FLAGS_www_root;
    config.temperature = FLAGS_temperature;
    config.max_tokens = FLAGS_max_tokens;
    config.sensenova_end_point = FLAGS_sensenova_endpoint;
    config.ollama_end_point = FLAGS_ollama_endpoint;
    config.ollama_model_name = FLAGS_ollama_model_name;
    config.ollama_model_desc = FLAGS_ollama_model_desc;

    // 密钥只从服务端读取。优先使用环境变量，其次是用户目录中的私有文件。
    const char* apiKey = std::getenv("SENSENOVA_API_KEY");
    if (apiKey && *apiKey)
        config.sensenova_api_key = apiKey;
    else if (const char* home = std::getenv("HOME"))
    {
        std::ifstream keyFile(std::string(home) + "/.config/ai_sdk_Chat/sensenova.key");
        keyFile >> config.sensenova_api_key;
    }
    // 老版本把商汤密钥存在这个变量里。
    if (config.sensenova_api_key.empty())
    {
        if (const char* legacy = std::getenv("DEEPSEEK_API_KEY"))
            config.sensenova_api_key = legacy;
    }

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    core_chat_server::ChatServer server(config);
    if (!server.start())
    {
        return 1;
    }
    while (!stopRequested && server.isRunning())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    server.stop();
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << std::endl;
    return 1;
}
