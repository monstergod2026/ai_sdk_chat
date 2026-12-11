#pragma once

#include <string>
#include <time.h>
#include <vector>
using std::string;

namespace ai_sdk_core
{
//消息结构
struct Message
{
    string id;        // 消息唯一标识符​
    string role;      // "user" or "assistant"
    string content;   // 消息内容​
    time_t timestamp; // 消息生成时间​
};
// 会话结构​
struct Session
{
    std::string id;                // 会话内容​
    std::string model_name;        // 模型名称​
    std::vector<Message> messages; // 消息列表​
    time_t created_at;             // 消息创建时间​
    time_t updated_at;             // 消息更新时间​
    Session(const std::string& model)
        : model_name(model)
        , created_at(time(nullptr))
        , updated_at(time(nullptr))
    {
    }
};
struct Config
{
    virtual ~Config() = default; // 启用运行时类型识别​
    std::string model_name;      // 模型名称​
    double temperature = 0.7;    // 采样温度​
    int max_tokens = 2048;       // 最大tokens数​
};
// API配置结构​
// Ollama本地接入大模型，不需要api key，因此将api
// key单独拎出来​
struct ApiConfig : public Config
{
    std::string api_key; // 接入模型时认证信息​
    std::string end_point; // 模型服务地址
};
// Ollama 配置结构
struct OllamaConfig : public Config
{
    std::string end_point; // Ollama 服务地址
    std::string model_desc; // 模型描述
};
// LLM模型信息​
struct ModelInfo
{
    std::string _name;     // 模型名称​
    std::string _desc;     // 模型描述​
    std::string _provider; // 模型提供者​
    std::string _endpoint; // 模型base url​
    bool _isAvailable;     // 模型是否被初始化​
    ModelInfo(const std::string& name, const std::string& desc = "", const std::string provider = "",
              const std::string endpoint = "")
        : _name(name)
        , _desc(desc)
        , _provider(provider)
        , _endpoint(endpoint)
        , _isAvailable(false)
    {
    }
};

} // namespace ai_sdk_core