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
    // 允许部分模型不可用，但至少要有一个配置成功。
    _initialized = !_configs.empty();
    return _initialized;
}

// 创建会话
std::string ChatSDK::createSession(const std::string& name)
{
    const auto modelName = ai_sdk_core::canonicalModel(name);
    if (!_initialized)
    {
        ERR("ChatSDK is not initialized!!!");
        return "";
    }
    if (!_llmManager.isModelAvailable(modelName))
        return "";
    std::string sessionId = _sessionManager.createSession(modelName);
    if (sessionId.empty())
        return "";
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
    auto session = getSession(sessionId);
    if (!session)
        return false;
    std::unique_lock<std::mutex> lock(*session->turnMutex, std::try_to_lock);
    if (!lock.owns_lock())
        return false;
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
    return sendTurn(sessionId, message, nullptr);
}

bool ChatSDK::sendMessageStream(const std::string sessionId, const std::string& message,
                                std::function<void(const std::string&, bool)> callback)
{
    if (!callback)
        return false;
    return !sendTurn(sessionId, message, callback).empty();
}

// 普通和流式发送共用校验、历史记录和落库逻辑。
std::string ChatSDK::sendTurn(const std::string& sessionId, const std::string& message,
                              const std::function<void(const std::string&, bool)>& callback)
{
    auto session = getSession(sessionId);
    if (!_initialized || !session || message.empty())
        return "";

    // 一次只允许一个请求修改同一会话，避免两轮上下文交错。
    std::unique_lock<std::mutex> lock(*session->turnMutex, std::try_to_lock);
    if (!lock.owns_lock())
        return "";
    // 加锁后再取一次快照，防止会话刚被删除或上一轮刚完成。
    auto current = getSession(sessionId);
    if (!current)
        return "";

    auto it = _configs.find(session->model_name);
    if (it == _configs.end())
        return "";
    std::map<std::string, std::string> requestParams;
    requestParams["temperature"] = std::to_string(it->second->temperature);
    requestParams["max_tokens"] = std::to_string(it->second->max_tokens);

    Message userMessage{"", "user", message, std::time(nullptr)};
    auto& history = current->messages;
    history.push_back(userMessage);
    std::string response;
    try
    {
        if (callback)
            response = _llmManager.sendMessageStream(session->model_name, history, requestParams, callback);
        else
            response = _llmManager.sendMessage(session->model_name, history, requestParams);
    }
    catch (const std::exception& error)
    {
        ERR("模型请求失败: {}", error.what());
        return "";
    }
    if (response.empty())
        return "";

    Message assistantMsg{"", "assistant", response, std::time(nullptr)};
    if (!_sessionManager.saveTurn(sessionId, userMessage, assistantMsg))
        return "";
    return response;
}

// 注册所有模型
void ChatSDK::registerAllProvider(const std::vector<std::shared_ptr<Config>>& configs)
{
    const std::string senseNovaName = ai_sdk_core::senseNovaModel;
    if (!_llmManager.isModelAvailable(senseNovaName))
    {
        auto senseNovaProvider = std::make_unique<core_sensenova::SenseNovaProvider>();
        _llmManager.registerProvider(senseNovaName, std::move(senseNovaProvider));
        INFO("register {} provider success!!!", senseNovaName);
    }

    // 按配置注册 Ollama 模型
    std::unordered_set<std::string> modelNames;
    for (const auto& config : configs)
    {
        auto ollamaConfig = std::dynamic_pointer_cast<OllamaConfig>(config);
        if (ollamaConfig)
        {
            const std::string& modelName = ollamaConfig->model_name;
            if (!modelName.empty() && ai_sdk_core::canonicalModel(modelName) != senseNovaName && modelNames.insert(modelName).second)
            {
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
        if (!config || config->model_name.empty())
            continue;
        if (auto apiConfig = std::dynamic_pointer_cast<ApiConfig>(config))
        {
            INFO("初始化 API 模型配置 model_name={} temperature={}", apiConfig->model_name, apiConfig->temperature);
            if (ai_sdk_core::canonicalModel(apiConfig->model_name) == ai_sdk_core::senseNovaModel)
            {
                apiProviderInit(ai_sdk_core::senseNovaModel, apiConfig);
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
    if (!apiConfig || apiConfig->api_key.empty() || apiConfig->end_point.empty())
    {
        ERR("api key is required for ChatSDK!!!");
        return false;
    }
    if (_llmManager.isModelAvailable(modelName))
    {
        ERR("{} api model has initialized!!!", modelName);
        return false;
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
    if (!ollamaConfig || ollamaConfig->end_point.empty() || ai_sdk_core::canonicalModel(modelName) == ai_sdk_core::senseNovaModel)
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
