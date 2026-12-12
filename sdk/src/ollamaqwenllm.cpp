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
bool QwenProvide::initModel(const std::map<std::string, std::string>& model_config)
{
    auto it = model_config.find("end_point");
    if (it == model_config.end() || it->second.empty())
    {
        ERR("没有endpoint加载失败");
        return false;
    }
    // ollama 不需要 apikey
    _end_point = it->second;
    if (model_config.count("model_name"))
        _modelName = model_config.at("model_name");
    if (model_config.count("model_desc"))
        _modelDesc = model_config.at("model_desc");
    _isAvailable = !_modelName.empty();
    return _isAvailable;
}
// 检测模型是否有效​
bool QwenProvide::isAvailable()
{
    return _isAvailable;
}
// 获取模型名称​
std::string QwenProvide::getModelName() const
{
    return _modelName;
}
// 获取模型描述信息​
std::string QwenProvide::getModelDesc() const
{
    return _modelDesc;
}
// 发送消息给模型​
std::string QwenProvide::sendMessage(const std::vector<Message>& messages,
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
    // Ollama 用 num_predict 表示 SDK 的 max_tokens。
    option["temperature"] = request_param.count("temperature") ? std::stod(request_param.at("temperature")) : 0.9;
    option["num_predict"] = request_param.count("max_tokens") ? std::stoi(request_param.at("max_tokens")) : 8192;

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
std::string QwenProvide::sendMessageStream(const std::vector<Message>& messages,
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
    // Ollama 用 num_predict 表示 SDK 的 max_tokens。
    option["temperature"] = request_param.count("temperature") ? std::stod(request_param.at("temperature")) : 0.9;
    option["num_predict"] = request_param.count("max_tokens") ? std::stoi(request_param.at("max_tokens")) : 8192;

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

    //构建客户端
    httplib::Client cli(_end_point);
    cli.set_read_timeout(300, 0); // 流式响应需要更长的时间，设置超时时间为300秒
    cli.set_connection_timeout(60, 0);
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
    bool streamFinish = false; // 标记流式响应是否完成
    std::string fullResponse;  // 累积完整的响应

    //接受响应头
    req.response_handler = [&](const httplib::Response& res)
    {
        if (res.status != 200)
        {
            gotError = true;
            errorMsg = "HTTP status code: " + std::to_string(res.status);
            ERR("{}", errorMsg);
            return false; // 终止请求
        }
        return true; // 继续接收后续数据
    };
    // 一次网络读取可能只有半行，也可能包含多行 JSON。
    auto parseLine = [&](const std::string& line)
    {
        if (line.empty() || line == "\r")
            return true;
        Json::Value answer;
        Json::CharReaderBuilder reader;
        std::string errors;
        std::istringstream input(line);
        if (!Json::parseFromStream(reader, input, &answer, &errors) ||
            !answer.isObject() || answer.isMember("error") || !answer["done"].isBool())
            return false;
        if (answer["message"]["content"].isString())
        {
            auto content = answer["message"]["content"].asString();
            fullResponse += content;
            if (!content.empty())
                callback(content, false);
        }
        streamFinish = answer["done"].asBool();
        return true;
    };
    req.content_receiver = [&](const char* data, size_t len, uint64_t, uint64_t)
    {
        buffer.append(data, len);
        size_t pos;
        while (!streamFinish && (pos = buffer.find('\n')) != std::string::npos)
        {
            if (!parseLine(buffer.substr(0, pos)))
                return false;
            buffer.erase(0, pos + 1);
        }
        return true;
    };
    //发送
    auto res = cli.send(req);
    if (!res || gotError)
        return "";
    // 最后一行可能没有换行符，必须确认收到 done 才能保存。
    if (!streamFinish && !buffer.empty() && !parseLine(buffer))
        return "";
    if (!streamFinish)
        return "";
    callback("", true);
    return fullResponse;
}
} // namespace core_ollama