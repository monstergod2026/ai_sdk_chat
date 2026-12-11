#include "../include/chat_sdk.h"

namespace core_chat_sdk
{
using ai_sdk_core::ApiConfig;
using ai_sdk_core::Config;
using ai_sdk_core::Message;
using ai_sdk_core::ModelInfo;
using ai_sdk_core::OllamaConfig;
using ai_sdk_core::Session;

// 初始化模型
bool ChatSDK::initModels(const std::vector<std::shared_ptr<Config>>& configs)
{
    registerAllProvider(configs);
    initProviders(configs);
    _initialized = true;
    return true;
}

// 创建会话
std::string ChatSDK::createSession(const std::string& modelName)
{
    if (!_initialized)
    {
        ERR("ChatSDK is not initialized!!!");
        return "";
    }
    std::string sessionId = _sessionManager.createSession(modelName);
    INFO("create session {} success with model {}!!!", sessionId, modelName);
    return sessionId;
}

// 获取会话
std::shared_ptr<Session> ChatSDK::getSession(const std::string& sessionId)
{
    return _sessionManager.getSession(sessionId);
}

// 获取所有会话列表
std::vector<std::string> ChatSDK::getSessionList()
{
    return _sessionManager.getSessionList();
}

// 删除会话
bool ChatSDK::deleteSession(const std::string& sessionId)
{
    bool result = _sessionManager.deleteSession(sessionId);
    if (result)
    {
        INFO("delete session {} success!!!", sessionId);
    }
    return result;
}

// 获取可用模型列表
std::vector<ModelInfo> ChatSDK::getAvailableModels()
{
    return _llmManager.getAvailableModel();
}

// 发送消息 - 全量返回
std::string ChatSDK::sendMessage(const std::string sessionId, const std::string& message)
{
    if (!_initialized)
    {
        ERR("ChatSDK is not initialized!!!");
        return "";
    }

    auto session = _sessionManager.getSession(sessionId);
    if (!session)
    {
        ERR("sessionId {} not found!!!", sessionId);
        return "";
    }

    // 构建消息并添加至会话
    Message userMessage{"", "user", message, std::time(nullptr)};
    _sessionManager.addMessage(sessionId, userMessage);

    // 构建请求参数
    auto it = _configs.find(session->model_name);
    if (it == _configs.end())
    {
        ERR("config model {} not found!!!", session->model_name);
        return "";
    }
    std::map<std::string, std::string> requestParams;
    requestParams["temperature"] = std::to_string(it->second->temperature);
    requestParams["max_tokens"] = std::to_string(it->second->max_tokens);

    // 发送完整会话历史
    std::vector<Message> history = _sessionManager.getSessionHistory(sessionId);
    std::string response = _llmManager.sendMessage(session->model_name, history, requestParams);

    // 添加助手响应并更新会话时间
    Message assistantMsg{"", "assistant", response, std::time(nullptr)};
    _sessionManager.addMessage(sessionId, assistantMsg);
    _sessionManager.updateSessionTimestamp(sessionId);
    INFO("Message send and response received for session {}, round {}", sessionId, history.size() / 2 + 1);
    return response;
}

// 发送消息 - 流式响应
void ChatSDK::sendMessageStream(const std::string sessionId, const std::string& message,
                               std::function<void(const std::string&, bool)> callback)
{
    if (!_initialized)
    {
        ERR("ChatSDK is not initialized!!!");
        return;
    }

    auto session = _sessionManager.getSession(sessionId);
    if (!session)
    {
        ERR("sessionId {} not found!!!", sessionId);
        return;
    }

    // 构建消息并添加至会话
    Message userMessage{"", "user", message, std::time(nullptr)};
    _sessionManager.addMessage(sessionId, userMessage);

    // 构建请求参数
    auto it = _configs.find(session->model_name);
    if (it == _configs.end())
    {
        ERR("config model {} not found!!!", session->model_name);
        return;
    }
    std::map<std::string, std::string> requestParams;
    requestParams["temperature"] = std::to_string(it->second->temperature);
    requestParams["max_tokens"] = std::to_string(it->second->max_tokens);

    // 发送完整会话历史
    std::vector<Message> history = _sessionManager.getSessionHistory(sessionId);
    std::string response = _llmManager.sendMessageStream(session->model_name, history, requestParams, callback);

    // 添加助手响应并更新会话时间
    Message assistantMsg{"", "assistant", response, std::time(nullptr)};
    _sessionManager.addMessage(sessionId, assistantMsg);
    _sessionManager.updateSessionTimestamp(sessionId);
    INFO("Message send and response received for session {}, round {}", sessionId, history.size() / 2 + 1);
}

// 注册所有模型
void ChatSDK::registerAllProvider(const std::vector<std::shared_ptr<Config>>& configs)
{
    const std::string deepseekName = "deepseek_chat";
    if (!_llmManager.isModelAvailable(deepseekName))
    {
        auto senseNovaProvider = std::make_unique<core_deepseek::SenseNovaProvider>();
        _llmManager.registerProvider(deepseekName, std::move(senseNovaProvider));
        INFO("register {} provider success!!!", deepseekName);
    }

    // 按配置注册 Ollama 模型
    std::unordered_set<std::string> modelNames;
    for (const auto& config : configs)
    {
        auto ollamaConfig = std::dynamic_pointer_cast<OllamaConfig>(config);
        if (ollamaConfig)
        {
            const std::string& modelName = ollamaConfig->model_name;
            if (modelNames.find(modelName) == modelNames.end())
            {
                modelNames.insert(modelName);
                if (!_llmManager.isModelAvailable(modelName))
                {
                    auto ollamaProvider = std::make_unique<core_ollama::QwenProvide>();
                    _llmManager.registerProvider(modelName, std::move(ollamaProvider));
                    INFO("ollama register {} provider success!!!", modelName);
                }
            }
        }
    }
}

// 初始化所有模型提供者
void ChatSDK::initProviders(const std::vector<std::shared_ptr<Config>>& configs)
{
    for (const auto& config : configs)
    {
        if (auto apiConfig = std::dynamic_pointer_cast<ApiConfig>(config))
        {
            INFO("初始化 API 模型配置 model_name={} temperature={}", apiConfig->model_name, apiConfig->temperature);
            if (apiConfig->model_name == "deepseek_chat")
            {
                apiProviderInit(apiConfig->model_name, apiConfig);
            }
            else
            {
                ERR("不支持的 API 模型配置类型 {}", apiConfig->model_name);
            }
        }
        else if (auto ollamaConfig = std::dynamic_pointer_cast<OllamaConfig>(config))
        {
            INFO("初始化 Ollama 模型配置 model_name={} end_point={}", ollamaConfig->model_name,
                 ollamaConfig->end_point);
            ollamaProviderInit(ollamaConfig->model_name, ollamaConfig);
        }
        else
        {
            ERR("暂未支持的模型 {}", config->model_name);
        }
    }
}

// 初始化模型提供者 - 通过 API 调用
bool ChatSDK::apiProviderInit(const std::string& modelName, const std::shared_ptr<ApiConfig>& apiConfig)
{
    if (modelName.empty())
    {
        ERR("model name is required for ChatSDK!!!");
        return false;
    }
    if (!apiConfig || apiConfig->api_key.empty())
    {
        ERR("api key is required for ChatSDK!!!");
        return false;
    }
    if (_llmManager.isModelAvailable(modelName))
    {
        ERR("{} api model has initialized!!!", modelName);
    }

    std::map<std::string, std::string> modelParams;
    modelParams["api_key"] = apiConfig->api_key;
    modelParams["end_point"] = apiConfig->end_point;
    bool initSuccess = _llmManager.initModel(modelName, modelParams);
    if (!initSuccess)
    {
        ERR("Failed to init {} model provider with api key", modelName);
        return false;
    }

    _configs[modelName] = apiConfig;
    INFO("chat sdk init {} model provider success with api key", modelName);
    INFO("Config info: temperature - {}, max_tokens - {}", apiConfig->temperature, apiConfig->max_tokens);
    return true;
}

// 初始化模型提供者 - 通过 Ollama
bool ChatSDK::ollamaProviderInit(const std::string& modelName, const std::shared_ptr<OllamaConfig>& ollamaConfig)
{
    if (modelName.empty())
    {
        ERR("ollama model name is required for ChatSDK!!!");
        return false;
    }
    if (!ollamaConfig && ollamaConfig->end_point.empty())
    {
        ERR("ollama endpoint is required for ChatSDK!!!");
        return false;
    }
    if (_llmManager.isModelAvailable(modelName))
    {
        ERR("ollama {} has initialized!!!", modelName);
        return false;
    }

    std::map<std::string, std::string> modelParams;
    modelParams["model_name"] = modelName;
    modelParams["end_point"] = ollamaConfig->end_point;
    modelParams["model_desc"] = ollamaConfig->model_desc;
    bool initSuccess = _llmManager.initModel(modelName, modelParams);
    if (!initSuccess)
    {
        ERR("Failed to init ollama {} with endpoint {}", modelName, ollamaConfig->end_point);
        return false;
    }

    _configs[modelName] = ollamaConfig;
    INFO("ChatSDK init ollama {} success with endpoint {}", modelName, ollamaConfig->end_point);
    return true;
}
} // namespace core_chat_sdk
