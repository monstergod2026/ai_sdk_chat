#pragma once
#include "comm.h"
#include "llm_manager.h"
#include "session_manager.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "sensenova_provider.h"
#include "ollamaqwenllm.h"
#include "util/logger.h"
#include <ctime>
#include <map>
#include <unordered_set>
#include <utility>

namespace core_chat_sdk
{
class ChatSDK
{
public:
    // 初始化模型
    bool initModels(const std::vector<std::shared_ptr<ai_sdk_core::Config>>& configs);
    // 创建会话
    std::string createSession(const std::string& modelName);
    // 获取会话
    std::shared_ptr<ai_sdk_core::Session> getSession(const std::string& sessionId);
    // 获取所有会话列表
    std::vector<std::string> getSessionList();
    std::vector<ai_sdk_core::SessionSummary> getSessionSummaries() const;
    bool hasSession(const std::string& id) const { return _sessionManager.hasSession(id); }
    // 删除会话
    bool deleteSession(const std::string& sessionId);
    // 获取可用模型列表
    std::vector<ai_sdk_core::ModelInfo> getAvailableModels();
    // 发送消息 - 全量返回
    std::string sendMessage(const std::string sessionId, const std::string& message);
    // 发送消息 - 流式响应
    // 只有模型完整返回并保存成功才返回 true。
    bool sendMessageStream(const std::string sessionId, const std::string& message,
                           std::function<void(const std::string&, bool)> callback);

private:
    std::string sendTurn(const std::string& sessionId, const std::string& message,
                         const std::function<void(const std::string&, bool)>& callback);
    // 注册所有模型
    void registerAllProvider(const std::vector<std::shared_ptr<ai_sdk_core::Config>>& configs);
    // 初始化所有模型提供者
    void initProviders(const std::vector<std::shared_ptr<ai_sdk_core::Config>>& configs);
    // 初始化模型提供者 - 通过 API 调用
    bool apiProviderInit(const std::string& modelName, const std::shared_ptr<ai_sdk_core::ApiConfig>& apiConfig);
    // 初始化模型提供者 - 通过 Ollama
    bool ollamaProviderInit(const std::string& modelName,
                            const std::shared_ptr<ai_sdk_core::OllamaConfig>& ollamaConfig);

    bool _initialized = false;
    std::unordered_map<std::string, std::shared_ptr<ai_sdk_core::Config>> _configs;
    core_llm_manager::LLMManager _llmManager;
    core_session_manager::SessionManager _sessionManager;
};
} // namespace core_chat_sdk
