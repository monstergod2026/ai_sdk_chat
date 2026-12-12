#pragma once

#include "../sdk/include/chat_sdk.h"
#include "../sdk/include/httplib.h"
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>

namespace core_chat_server
{
struct ServerConfig
{
    std::string host = "127.0.0.1";
    int port = 8080;
    std::string www_root = "./www";

    double temperature = 0.7;
    int max_tokens = 2048;

    std::string sensenova_api_key;
    std::string sensenova_end_point = "https://token.sensenova.cn";
    std::string ollama_end_point = "http://127.0.0.1:11435";
    std::string ollama_model_name = "qwen3.5:2b-q4_K_M";
    std::string ollama_model_desc = "通过 Ollama 接入的 Qwen 模型";
};

class ChatServer
{
public:
    explicit ChatServer(const ServerConfig& config);
    ~ChatServer();

    bool start();
    void stop();
    bool isRunning() const;

private:
    void setHttpRoutes();
    void handleGetModels(httplib::Response& resp);
    void handleCreateSession(const httplib::Request& req, httplib::Response& resp);
    void handleGetSessions(httplib::Response& resp);
    void handleGetSessionHistory(const httplib::Request& req, httplib::Response& resp);
    void handleDeleteSession(const httplib::Request& req, httplib::Response& resp);
    void handleSendMessage(const httplib::Request& req, httplib::Response& resp);
    void handleSendMessageStream(const httplib::Request& req, httplib::Response& resp);

    ServerConfig _config;
    std::unique_ptr<core_chat_sdk::ChatSDK> _chatSDK;
    std::unique_ptr<httplib::Server> _httpServer;
    // 从注册 SSE 回调到响应释放，禁止删除正在发送的会话。
    std::mutex _streamMutex;
    std::unordered_set<std::string> _streaming;
    std::thread _httpThread;
};
} // namespace core_chat_server
