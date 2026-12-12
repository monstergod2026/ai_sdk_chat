#include "../include/llm_manager.h"
namespace core_llm_manager
{
bool LLMManager::registerProvider(const std::string& name, std::unique_ptr<LLMProvider> provider)
{
    if (!provider || name.empty() || _providers.count(name))
    {
        ERR("模型为空或注册名重复");
        return false;
    }
    // C++17 的 insert_or_assign 在键不存在时直接插入，存在时赋值，不需要默认构造 ModelInfo。
    _models.insert_or_assign(name, ModelInfo(name));

    return _providers.insert({name, std::move(provider)}).second;
}

// 初始化指定模型​
bool LLMManager::initModel(const std::string& modelName, const std::map<std::string, std::string>& modelParams)
{
    auto provider = _providers.find(modelName);
    if (provider == _providers.end())
    {
        ERR("模型 {} 未注册: ", modelName);
        return false;
    }
    bool result = provider->second->initModel(modelParams);
    if (result)
    {
        INFO("初始化 {} 成功: ", modelName);
        _models.at(modelName)._isAvailable = true;
        _models.at(modelName)._desc = provider->second->getModelDesc();
    }
    else
    {
        ERR("初始化 {} 失败: ", modelName);
        _models.at(modelName)._isAvailable = false;
    }
    return result;
}

// 获取可用模型列表​
std::vector<ModelInfo> LLMManager::getAvailableModel() const
{
    std::vector<ModelInfo> models;
    // cpp17 新增的结构绑定绑定键值对的引用
    for (auto& model : _models)
    {
        if (model.second._isAvailable)
        {
            models.push_back(model.second);
        }
    }
    return models;
}

// 检查模型是否可用​
bool LLMManager::isModelAvailable(const std::string& modelName) const
{
    auto provider = _providers.find(modelName);
    if (provider == _providers.end())
    {
        return false;
    }
    return provider->second->isAvailable();
}

// 发送消息到指定模型​
std::string LLMManager::sendMessage(const std::string& modelName, const std::vector<Message>& messages,
                                    const std::map<std::string, std::string>& requestParams)
{
    auto provider = _providers.find(modelName);
    if (provider == _providers.end())
    {
        ERR("未添加模型 {} : ", modelName);
        return "";
    }
    // 检查模型是否可用
    if (!isModelAvailable(modelName))
    {
        ERR("模型 {} 不可用: ", modelName);
        return "";
    }
    return provider->second->sendMessage(messages, requestParams);
}

// 发送消息到指定模型，流式响应​
std::string LLMManager::sendMessageStream(const std::string& modelName, const std::vector<Message>& messages,
                                          const std::map<std::string, std::string>& requestParam,
                                          std::function<void(const std::string&, bool)> callback)
{
    auto provider = _providers.find(modelName);
    if (provider == _providers.end())
    {

        ERR("未添加模型 {} : ", modelName);
        return "";
    }
    if (!isModelAvailable(modelName))
    {
        ERR("模型 {} 不可用: ", modelName);
        return "";
    }
    return provider->second->sendMessageStream(messages, requestParam, callback);
}

} // namespace core_llm_manager
