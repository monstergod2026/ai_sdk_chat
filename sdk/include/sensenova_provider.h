#pragma once
// #define CPPHTTPLIB_OPENSSL_SUPPORT
#include "httplib.h"
#include "llmprovider.h"
#include "util/logger.h"
#include <jsoncpp/json/json.h>
using namespace core_llm;
using namespace core_logger;
using namespace Json;
namespace core_sensenova
{
class SenseNovaProvider : public LLMProvider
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
};
} // namespace core_sensenova

// 兼容早期 SDK 的命名空间。
namespace core_deepseek = core_sensenova;
