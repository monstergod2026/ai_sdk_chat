#include "../include/ollamaqwenllm.h"
#include "../include/httplib.h"
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>
namespace core_ollama
{
// 初始化模型​
bool Ollamaqwen::initModel(const std::map<std::string, std::string>& model_config)
{
    auto it = model_config.find("end_point");
    if (it == model_config.end())
    {
        ERR("没有endpoint加载失败");
    }
    // ollama 不需要 apikey
    _end_point = it->second;
    _isAvailable = true;
    return true;
}
// 检测模型是否有效​
bool Ollamaqwen::isAvailable()
{
    return _isAvailable;
}
// 获取模型名称​
std::string Ollamaqwen::getModelName() const
{
    return "qwen3.5:2b-q4_K_M";
}
// 获取模型描述信息​
std::string Ollamaqwen::getModelDesc() const
{
    return "本地部署的模型";
}
// 发送消息给模型​
std::string Ollamaqwen::sendMessage(const std::vector<Message>& messages,
                                    const std::map<std::string, std::string>& request_param)
{
    //判断模型是否运行
    if (!isAvailable())
    {
        ERR("qwen模型掉线");
        return "";
    }

    //设置参数
    Json::Value option;
    option["temperature"] = 0.9;
    option["num_predict"] = 8 * 1024; //输出大小 8k

    Json::Value json;
    json["model"] = getModelName();
    json["stream"] = false; // 是否流式返回
    json["option"] = option;

    //序列化
    Json::StreamWriterBuilder write;
    string body = Json::writeString(write, json);

    //发送请求
    httplib::Client cli(_end_point);
    auto res = cli.Post("/v1/chat/completions", body, "application/json");
    if (!res)
    {
    }
}
// 发送消息给模型 - 流式响应​
std::string Ollamaqwen::sendMessageStream(const std::vector<Message>& messages,
                                          const std::map<std::string, std::string>& request_param,
                                          std::function<void(const std::string&, bool)> callback)
{
}
} // namespace core_ollama