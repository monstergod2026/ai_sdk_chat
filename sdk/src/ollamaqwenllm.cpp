#include "../include/ollamaqwenllm.h"
#include "../include/httplib.h"
#include <istream>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>
#include <string>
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
    json["options"] = option;
    json["messages"] = Json::Value(Json::arrayValue);
    for (auto& e : messages)
    {
        Json::Value item;

        item["role"] = e.role;
        item["content"] = e.content;

        json["messages"].append(item);
    }
    //序列化
    Json::StreamWriterBuilder write;
    string body = Json::writeString(write, json);
    INFO("序列化文件{}", body);

    //发送请求
    httplib::Client cli(_end_point);
    cli.set_connection_timeout(60, 0);
    cli.set_read_timeout(300, 0);
    auto res = cli.Post("/api/chat", body, "application/json");
    if (!res)
    {
        ERR("没有收到回复 {}", to_string(res.error()));
        return "";
    }
    else if (res->status != 200)
    {
        ERR("没有结果返回{} {}", res->status, res->body);
        return "";
    }
    //得到结果
    Json::Value answer;
    Json::CharReaderBuilder read;
    string errors;
    std::istringstream iss(res->body);
    string mes;
    bool ret = Json::parseFromStream(read, iss, &answer, &errors);
    if (!ret)
    {
        ERR("解析失败{}", errors);
    }
    if (answer.isMember("message") && answer["message"].isMember("content"))
    {
        mes = answer["message"]["content"].asString();
    }
    return mes;
}
// 发送消息给模型 - 流式响应​
std::string Ollamaqwen::sendMessageStream(const std::vector<Message>& messages,
                                          const std::map<std::string, std::string>& request_param,
                                          std::function<void(const std::string&, bool)> callback)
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
    json["stream"] = true; // 是否流式返回
    json["options"] = option;
    json["messages"] = Json::Value(Json::arrayValue);
    for (auto& e : messages)
    {
        Json::Value item;

        item["role"] = e.role;
        item["content"] = e.content;

        json["messages"].append(item);
    }
    //序列化
    Json::StreamWriterBuilder write;
    string body = Json::writeString(write, json);
    INFO("序列化文件{}", body);

    //构建客户端
    httplib::Client cli(_end_point);
    cli.set_read_timeout(300, 0); // 流式响应需要更长的时间，设置超时时间为300秒
    cli.set_read_timeout(60, 0);  // 设置超时时间为60秒
    //构建请求
    httplib::Request req;
    req.method = "POST";
    req.body = body;
    req.path = "/api/chat";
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
    req.content_receiver = [&](const char* data, size_t len, uint64_t offset, uint64_t total)
    {
        //判断响应头
        if (gotError)
        {
            ERR(errorMsg);
            return false;
        }
        //读取文件
        buffer.append(data, len);
        INFO("DeepSeekProvider sendMessageStream buffer: {}", buffer);

        //处理流式输入块
        size_t pos = 0;
        while ((pos = buffer.find("\n")) != std::string::npos)
        {
            // 截取当前找到的数据块
            string tmp = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);

            // 解析该块响应数据的中模型返回的有效数据
            // 处理空行和注释，注意：以:开头的行是注释行，需要忽略
            if (tmp.empty() || tmp[0] == ':')
            {
                continue;
            }
            //反序列化
            Json::Value answer;
            Json::CharReaderBuilder read;
            string errors;
            std::istringstream iss(tmp);
            if (Json::parseFromStream(read, iss, &answer, &errors))
            {
                // 模型返回的json格式的数据现在就保存在modelDataJson
                if (answer.isMember("message") && answer["message"].isMember("content"))
                {
                    std::string content = answer["message"]["content"].asString();
                    // 处理deltaContent，例如追加到fullResponse
                    fullResponse += content;
                    // 将本次解析出的模型返回的有效数据转给调用sendMessageStraem函数的用户使用---callback
                    callback(content, false);
                }
                // 判断是否结束
                if (answer.isMember("done"))
                {
                    if (answer["done"].asBool())
                    {
                        callback("", true);
                        streamFinish = true;
                        return true;
                    }
                }
                else
                {
                    ERR("没有done属性");
                }
            }
            else
            {
                WARN("DeepSeekProvider sendMessageStream parse modelDataJson error: {}", errors);
            }
        };
        return true;
    };
    //发送
    auto res = cli.send(req);
    if (!res)
    {
        ERR("未收到请求头{}", to_string(res.error()));
    }
    if (!streamFinish)
    {
        WARN("stream ended without [DONE] marker");
        callback("", true);
    }
    return fullResponse;
}
} // namespace core_ollama