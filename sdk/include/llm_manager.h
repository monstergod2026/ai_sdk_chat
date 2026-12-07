#pragma once
#include "./util/logger.h"
#include "llmprovider.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
namespace core_llm_manager
{
using namespace core_llm;
using namespace core_logger;
// LLM 管理​
class LLMManager
{
public:
    // 注册 LLM 提供者​
    bool registerProvider(const std::string& name, std::unique_ptr<LLMProvider> provider);

    // 初始化指定模型​
    bool initModel(const std::string& modelName, const std::map<std::string, std::string>& modelParams);

    // 获取可用模型列表​
    std::vector<ModelInfo> getAvailableModel() const;

    // 检查模型是否可用​
    bool isModelAvailable(const std::string& modelName) const;

    // 发送消息到指定模型​
    std::string sendMessage(const std::string& modelName, const std::vector<Message>& messages,
                            const std::map<std::string, std::string>& requestParams);
                            
    // 发送消息到指定模型，流式响应​
    std::string sendMessageStream(const std::string& modelName, const std::vector<Message>& messages,
                                  const std::map<std::string, std::string>& requestParam,
                                  std::function<void(const std::string&, bool)> callback);

private:
    std::unordered_map<std::string, std::unique_ptr<LLMProvider>> _providers;
    std::unordered_map<std::string, ModelInfo> _models;
};
} // namespace core_llm_manager