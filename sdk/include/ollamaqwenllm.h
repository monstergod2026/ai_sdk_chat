#include "./util/logger.h"
#include "llmprovider.h"
#pragma once
using namespace core_llm;
namespace core_ollama
{
class QwenProvide : public LLMProvider
{
public:
    // 初始化模型​
    virtual bool initModel(const std::map<std::string, std::string>& model_config);
    // 检测模型是否有效​
    virtual bool isAvailable();
    // 获取模型名称​
    virtual std::string getModelName() const;
    // 获取模型描述信息​
    virtual std::string getModelDesc() const;
    // 发送消息给模型​
    virtual std::string sendMessage(const std::vector<Message>& messages,
                                    const std::map<std::string, std::string>& request_param);
    // 发送消息给模型 - 流式响应​
    virtual std::string sendMessageStream(const std::vector<Message>& messages,
                                          const std::map<std::string, std::string>& request_param,
                                          std::function<void(const std::string&, bool)> callback);

private:
    std::string _modelName = "qwen3.5:2b-q4_K_M";
    std::string _modelDesc = "本地部署的模型";
};
} // namespace core_ollama