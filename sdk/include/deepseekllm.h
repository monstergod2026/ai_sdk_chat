#pragma once
#include "llmprovider.h"
#include "util/logger.h"
using namespace core_llm;
using namespace core_logger;
namespace core_deepseek
{
class DSProvide : public LLMProvide
{
    // 初始化模型​
    bool initModel(const std::map<std::string, std::string>& model_config);
    // 检测模型是否有效​
    bool isAvailable();
    // 获取模型名称​
    std::string getModelName() const;
    // 获取模型描述信息​
    std::string getModelDesc() const;
    // 发送消息给模型​
    std::string sendMessage(const std::vector<Message>& messages,
                            const std::map<std::string, std::string>& request_param);
    // 发送消息给模型 - 流式响应​
    std::string sendMessageStream(const std::vector<Message>& messages,
                                  const std::map<std::string, std::string>& request_param,
                                  std::function<void(const std::string&, bool)> callback);
};
} // namespace core_deepseek
