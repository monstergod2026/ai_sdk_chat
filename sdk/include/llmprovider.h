#pragma once
#include "comm.h"
#include <functional>
#include <map>
#include <string>
#include <vector>
using namespace ai_sdk_core;
namespace core_llm
{
using std::string;

class LLMProvider
{
public:
    // unique_ptr 通过基类指针释放不同的模型对象。
    virtual ~LLMProvider() = default;

    // 初始化模型​
    virtual bool initModel(const std::map<std::string, std::string>& model_config) = 0;
    // 检测模型是否有效​
    virtual bool isAvailable() = 0;
    // 获取模型名称​
    virtual std::string getModelName() const = 0;
    // 获取模型描述信息​
    virtual std::string getModelDesc() const = 0;
    // 发送消息给模型​
    virtual std::string sendMessage(const std::vector<Message>& messages,
                                    const std::map<std::string, std::string>& request_param) = 0;
    // 发送消息给模型 - 流式响应​
    virtual std::string sendMessageStream(const std::vector<Message>& messages,
                                          const std::map<std::string, std::string>& request_param,
                                          std::function<void(const std::string&, bool)> callback) = 0;

protected:
    //之后了解为什么写这些
    bool _isAvailable = false;
    string _api_key;
    string _end_point;
};
} // namespace core_llm