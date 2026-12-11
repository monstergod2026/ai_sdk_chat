#include "../include/sensenova_provider.h"
#include <cstddef>
#include <cstdint>
#include <jsoncpp/json/forwards.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>
#include <sstream>
#include <string>
namespace core_deepseek
{
// 初始化模型​
bool SenseNovaProvider::initModel(const std::map<std::string, std::string>& model_config)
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
    INFO("大模型创建完毕 endpoint={}", _end_point.c_str());
    return true;
}
// 检测模型是否有效​
bool SenseNovaProvider::isAvailable()
{
    return _isAvailable;
} // 获取模型名称​
string SenseNovaProvider::getModelName() const
{
    return "deepseek_chat";
}
// 获取模型描述信息​
string SenseNovaProvider::getModelDesc() const
{
    return "你好,我是deepseek"; //?感觉需要用户自己填
}
// 发送消息给模型​
string SenseNovaProvider::sendMessage(const std::vector<Message>& messages,
                              const std::map<std::string, std::string>& request_param) //忘记了具体参数
{
    if (!isAvailable())
    {
        ERR("SenseNovaProvider sendMessage model not available");
        return "";
    }
    //参数设置
    float temperature = 1.0;
    auto tem_it = request_param.find("temperature");
    if (tem_it != request_param.end())
    {
        temperature = std::stof(tem_it->second);
    }
    float top_p = 0.95;
    auto top_it = request_param.find("top_p");
    if (top_it != request_param.end())
    {
        top_p = std::stof(top_it->second);
    }
    int max_tokens = 1024 * 8;
    auto max_it = request_param.find("max_tokens");
    if (max_it != request_param.end())
    {
        max_tokens = std::stoi(max_it->second);
    }

    //构建json对象
    Json::Value json;
    Json::Value arr(Json::arrayValue);
    for (const auto& msg : messages)
    {
        Json::Value item;

        item["role"] = msg.role;
        item["content"] = msg.content;

        arr.append(item);
    }
    json["model"] = "sensenova-6.8-flash"; // bug1 固定模型了
    json["stream"] = false;
    json["temperature"] = temperature;
    json["top_p"] = top_p;
    json["max_tokens"] = max_tokens;
    json["messages"] = Json::Value(arr);
    //构造序列化
    Json::StreamWriterBuilder builder;
    string body = Json::writeString(builder, json);
    //构建请求
    httplib::Client cli(_end_point);
    httplib::Headers headers = {{"Authorization", "Bearer " + _api_key}};

    //发送请求
    auto res = cli.Post("/v1/chat/completions", headers, body, "application/json");
    string tmp = "";
    //结果
    if (!res)
    {
        ERR("没有请求返回 {}", to_string(res.error()));
    }
    else if (res->status != 200)
    {
        ERR("没有结果返回 {} {}", res->status, res->body);
    }
    else
    {
        Json::Value answer;
        Json::CharReaderBuilder read;
        string errors;
        std::istringstream iss(res->body);
        bool ret = Json::parseFromStream(read, iss, &answer, &errors);
        if (!ret)
        {
            ERR("解析失败 {}", errors);
        }
        else
        {
            tmp = answer["choices"][0]["message"]["content"].asString();
        }
    }
    return tmp;
}
// 发送消息给模型 - 流式响应​
string SenseNovaProvider::sendMessageStream(const std::vector<Message>& messages,
                                    const std::map<std::string, std::string>& request_param,
                                    std::function<void(const std::string&, bool)> callback)
{
    if (!isAvailable())
    {
        ERR("SenseNovaProvider sendMessage model not available");
        return "";
    }
    //参数设置
    float temperature = 1.0;
    auto tem_it = request_param.find("temperature");
    if (tem_it != request_param.end())
    {
        temperature = std::stof(tem_it->second);
    }
    float top_p = 0.95;
    auto top_it = request_param.find("top_p");
    if (top_it != request_param.end())
    {
        top_p = std::stof(top_it->second);
    }
    int max_tokens = 1024 * 8;
    auto max_it = request_param.find("max_tokens");
    if (max_it != request_param.end())
    {
        max_tokens = std::stoi(max_it->second);
    }

    //构建json对象
    Json::Value json;
    Json::Value arr(Json::arrayValue);
    for (const auto& msg : messages)
    {
        Json::Value item;

        item["role"] = msg.role;
        item["content"] = msg.content;

        arr.append(item);
    }
    json["model"] = "sensenova-6.8-flash"; // bug1 固定模型了
    json["stream"] = true;
    json["temperature"] = temperature;
    json["top_p"] = top_p;
    json["max_tokens"] = max_tokens;
    json["messages"] = Json::Value(arr); // message 忘记处理方式了
    //构造序列化
    Json::StreamWriterBuilder builder;
    string body = Json::writeString(builder, json);
    //构建客户端
    httplib::Client cli(_end_point);
    cli.set_read_timeout(300, 0); // 流式响应需要更长的时间，设置超时时间为300秒
    cli.set_read_timeout(60, 0);  // 设置超时时间为60秒
    //构建请求
    httplib::Request req;
    req.method = "POST";
    req.body = body;
    req.path = "/v1/chat/completions";
    req.set_header("Authorization", "Bearer " + _api_key);
    req.set_header("Content-Type", "application/json");

    // 流式处理变量
    string buffer;             // 接受流式响应的数据块
    bool gotError = false;     // 标记响应是否成功
    std::string errorMsg;      // 错误描述符
    int statue;                // 响应状态码
    bool streamFinish = false; // 标记流式响应是否完成
    std::string fullResponse;  // 累积完整的响应

    //接受响应头
    req.response_handler = [&](const httplib::Response& res)
    {
        if (res.status != 200)
        {
            gotError = true;
            errorMsg = "HTTP status code: " + std::to_string(res.status);
            return false; // 终止请求
        }
        return true; // 继续接收后续数据
    };
    //接收响应体
    req.content_receiver = [&](const char* data, size_t len, uint64_t offset, uint64_t total)
    {
        //验证响应头是否错误
        if (gotError)
        {
            return false;
        }

        //将数据添加到buffer
        buffer.append(data, len);
        INFO("SenseNovaProvider sendMessageStream buffer: {}", buffer);

        //处理流式输入块
        size_t pos = 0;
        while ((pos = buffer.find("\n\n")) != std::string::npos)
        {
            // 截取当前找到的数据块
            string tmp = buffer.substr(0, pos);
            buffer.erase(0, pos + 2);

            // 解析该块响应数据的中模型返回的有效数据
            // 处理空行和注释，注意：以:开头的行是注释行，需要忽略
            if (tmp.empty() || tmp[0] == ':')
            {
                continue;
            }

            //获取模型返回的有效数据  "data":
            if (tmp.compare(0, 6, "data: ") == 0)
            {
                std::string modelData = tmp.substr(6);
                // 检测是否为结束标记
                if (modelData == "[DONE]")
                {
                    callback("", true);
                    streamFinish = true;
                    return true;
                }

                //反序列化
                Json::Value answer;
                Json::CharReaderBuilder read;
                string errors;
                std::istringstream iss(modelData);
                if (Json::parseFromStream(read, iss, &answer, &errors))
                {
                    // 模型返回的json格式的数据现在就保存在modelDataJson
                    if (answer.isMember("choices") && answer["choices"].isArray() && !answer["choices"].empty() &&
                        answer["choices"][0].isMember("delta") && answer["choices"][0]["delta"].isMember("content"))
                    {
                        std::string content = answer["choices"][0]["delta"]["content"].asString();
                        // 处理deltaContent，例如追加到fullResponse
                        fullResponse += content;

                        // 将本次解析出的模型返回的有效数据转给调用sendMessageStraem函数的用户使用---callback
                        callback(content, false);
                    }
                }
                else
                {
                    WARN("SenseNovaProvider sendMessageStream parse modelDataJson error: {}", errors);
                }
            }
        };
        return true;
    };

    //发送请求
    auto res = cli.send(req);
    //结果
    if (!res)
    {
        ERR("没有请求返回 {}", to_string(res.error()));
    }
    if (!streamFinish)
    {
        WARN("stream ended without [DONE] marker");
        callback("", true);
    }
    return fullResponse;
}
} // namespace core_deepseek