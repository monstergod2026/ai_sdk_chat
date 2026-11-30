#include "../include/deepseekllm.h"
namespace core_deepseek
{
// 初始化模型​
bool DSProvide::initModel(const std::map<std::string, std::string>& model_config)
{
    auto api_key = model_config.find("api_key");
    if (api_key == model_config.end())
    {
        ERR("没有apikey,请重新输入");
        return false;
    }

    auto end_point = model_config.find("end_point");
    if (end_point == model_config.end())
    {
        ERR("没有endpoint,请重新输入");
        return false;
    }

    _api_key = api_key->second;
    _end_point = end_point->second;
    _isAvailable = true;
    INFO("大模型创建完毕 apikey=%s,endpoint=%s", _api_key.c_str(), _end_point.c_str());
    return true;
}
// 检测模型是否有效​
bool DSProvide::isAvailable()
{
    return _isAvailable;
} // 获取模型名称​
string DSProvide::getModelName() const
{
    return "deepseek_chat";
}
// 获取模型描述信息​
string DSProvide::getModelDesc() const
{
    return "你好,我是deepseek"; //?感觉需要用户自己填
}
// // 发送消息给模型​
// string DSProvide::sendMessage(const std::vector<Message>& messages, const std::map<std::string, std::string>&
// request_param);
// // 发送消息给模型 - 流式响应​
// string DSProvide::sendMessageStream(const std::vector<Message>& messages,
//                               const std::map<std::string, std::string>& request_param,
//                               std::function<void(const std::string&, bool)> callback);
} // namespace core_deepseek