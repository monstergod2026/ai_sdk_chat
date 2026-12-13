#include "chat_server.h"

#include <algorithm>
#include <jsoncpp/json/json.h>
#include <sstream>

namespace core_chat_server
{
namespace
{
void writeJsonResponse(httplib::Response& resp, int status, const std::string& message,
                       const Json::Value& data = Json::Value())
{
    Json::Value result;
    result["success"] = status >= 200 && status < 300;
    result["message"] = message;
    if (!data.isNull())
    {
        result["data"] = data;
    }

    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    writer["emitUTF8"] = true;
    resp.status = status;
    resp.set_content(Json::writeString(writer, result), "application/json; charset=utf-8");
}

bool readJsonRequest(const httplib::Request& req, httplib::Response& resp, Json::Value& body)
{
    std::istringstream input(req.body);
    Json::CharReaderBuilder reader;
    std::string errors;
    if (Json::parseFromStream(reader, input, &body, &errors) && body.isObject())
    {
        return true;
    }

    writeJsonResponse(resp, 400, "请求体必须是 JSON 对象");
    return false;
}

bool readMessageRequest(const httplib::Request& req, httplib::Response& resp, std::string& sessionId,
                        std::string& message)
{
    Json::Value body;
    if (!readJsonRequest(req, resp, body))
    {
        return false;
    }

    if (!body["session_id"].isString() || !body["message"].isString())
    {
        writeJsonResponse(resp, 400, "需要字符串字段 session_id 和 message");
        return false;
    }

    sessionId = body["session_id"].asString();
    message = body["message"].asString();
    if (sessionId.empty() || message.find_first_not_of(" \t\r\n") == std::string::npos)
    {
        writeJsonResponse(resp, 400, "会话和消息不能为空");
        return false;
    }
    return true;
}
} // namespace

ChatServer::ChatServer(const ServerConfig& config)
    : _config(config)
    , _chatSDK(std::make_unique<core_chat_sdk::ChatSDK>())
{
    std::vector<std::shared_ptr<ai_sdk_core::Config>> configs;
    if (!_config.sensenova_api_key.empty())
    {
        auto sensenovaConfig = std::make_shared<ai_sdk_core::ApiConfig>();
        sensenovaConfig->model_name = ai_sdk_core::senseNovaModel;
        sensenovaConfig->api_key = _config.sensenova_api_key;
        sensenovaConfig->end_point = _config.sensenova_end_point;
        sensenovaConfig->temperature = _config.temperature;
        sensenovaConfig->max_tokens = _config.max_tokens;
        configs.push_back(sensenovaConfig);
    }

    if (!_config.ollama_end_point.empty() && !_config.ollama_model_name.empty())
    {
        auto ollamaConfig = std::make_shared<ai_sdk_core::OllamaConfig>();
        ollamaConfig->model_name = _config.ollama_model_name;
        ollamaConfig->model_desc = _config.ollama_model_desc;
        ollamaConfig->end_point = _config.ollama_end_point;
        ollamaConfig->temperature = _config.temperature;
        ollamaConfig->max_tokens = _config.max_tokens;
        configs.push_back(ollamaConfig);
    }

    if (!_chatSDK->initModels(configs))
    {
        ERR("ChatSDK 初始化失败");
        return;
    }
    _httpServer = std::make_unique<httplib::Server>();
    setHttpRoutes();
}

ChatServer::~ChatServer()
{
    stop();
}

bool ChatServer::start()
{
    if (!_httpServer || _httpThread.joinable())
    {
        return false;
    }

    if (!_httpServer->set_mount_point("/", _config.www_root))
    {
        ERR("网页目录不可用 {}", _config.www_root);
        return false;
    }
    if (!_httpServer->bind_to_port(_config.host, _config.port))
    {
        ERR("无法监听 {}:{}", _config.host, _config.port);
        return false;
    }

    _httpThread = std::thread(
        [this]()
        {
            if (!_httpServer->listen_after_bind())
            {
                ERR("HTTP 服务器监听失败");
            }
        });
    _httpServer->wait_until_ready();
    if (!isRunning())
    {
        _httpThread.join();
        return false;
    }
    INFO("聊天服务器运行在 http://{}:{}", _config.host, _config.port);
    return true;
}

void ChatServer::stop()
{
    if (_httpThread.joinable())
    {
        _httpServer->stop();
        _httpThread.join();
    }
}

bool ChatServer::isRunning() const
{
    return _httpServer && _httpServer->is_running();
}

void ChatServer::setHttpRoutes()
{
    _httpServer->Get("/api/models",
                     [this](const httplib::Request&, httplib::Response& resp) { handleGetModels(resp); });
    _httpServer->Post("/api/session",
                      [this](const httplib::Request& req, httplib::Response& resp) { handleCreateSession(req, resp); });
    _httpServer->Get("/api/sessions",
                     [this](const httplib::Request&, httplib::Response& resp) { handleGetSessions(resp); });
    _httpServer->Get("/api/session/([^/]+)/history", [this](const httplib::Request& req, httplib::Response& resp)
                     { handleGetSessionHistory(req, resp); });
    _httpServer->Delete("/api/session/([^/]+)", [this](const httplib::Request& req, httplib::Response& resp)
                        { handleDeleteSession(req, resp); });
    _httpServer->Post("/api/message",
                      [this](const httplib::Request& req, httplib::Response& resp) { handleSendMessage(req, resp); });
    _httpServer->Post("/api/message/async", [this](const httplib::Request& req, httplib::Response& resp)
                      { handleSendMessageStream(req, resp); });
}

void ChatServer::handleGetModels(httplib::Response& resp)
{
    Json::Value data(Json::arrayValue);
    for (const auto& model : _chatSDK->getAvailableModels())
    {
        Json::Value item;
        item["name"] = model._name;
        item["desc"] = model._name == _config.ollama_model_name && !_config.ollama_model_desc.empty()
                           ? _config.ollama_model_desc
                           : model._desc;
        data.append(item);
    }
    writeJsonResponse(resp, 200, "已获取可用模型", data);
}

void ChatServer::handleCreateSession(const httplib::Request& req, httplib::Response& resp)
{
    Json::Value body;
    if (!readJsonRequest(req, resp, body))
    {
        return;
    }
    if (body.isMember("model") && !body["model"].isString())
    {
        writeJsonResponse(resp, 400, "model 必须是字符串");
        return;
    }

    const std::string modelName = body.get("model", _config.ollama_model_name).asString();

    const auto models = _chatSDK->getAvailableModels();
    const auto model = std::find_if(models.begin(), models.end(),
                                    [&](const ai_sdk_core::ModelInfo& item) { return item._name == modelName; });
    if (model == models.end())
    {
        writeJsonResponse(resp, 400, "所选模型不可用");
        return;
    }

    const std::string sessionId = _chatSDK->createSession(modelName);
    if (sessionId.empty())
    {
        writeJsonResponse(resp, 500, "创建会话失败");
        return;
    }

    Json::Value data;
    data["session_id"] = sessionId;
    data["model"] = modelName;
    writeJsonResponse(resp, 200, "已创建会话", data);
}

void ChatServer::handleGetSessions(httplib::Response& resp)
{
    Json::Value data(Json::arrayValue);
    for (const auto& session : _chatSDK->getSessionSummaries())
    {
        Json::Value item;
        item["id"] = session.id;
        item["model"] = session.model_name;
        item["created_at"] = static_cast<Json::Int64>(session.created_at);
        item["updated_at"] = static_cast<Json::Int64>(session.updated_at);
        item["message_count"] = static_cast<Json::UInt64>(session.message_count);
        item["first_user_message"] = session.first_user_message;
        data.append(item);
    }
    writeJsonResponse(resp, 200, "已获取会话列表", data);
}

void ChatServer::handleGetSessionHistory(const httplib::Request& req, httplib::Response& resp)
{
    const auto session = _chatSDK->getSession(req.matches[1].str());
    if (!session)
    {
        writeJsonResponse(resp, 404, "会话不存在");
        return;
    }

    Json::Value data(Json::arrayValue);
    for (const auto& message : session->messages)
    {
        Json::Value item;
        item["id"] = message.id;
        item["role"] = message.role;
        item["content"] = message.content;
        item["timestamp"] = static_cast<Json::Int64>(message.timestamp);
        data.append(item);
    }
    writeJsonResponse(resp, 200, "已获取会话历史", data);
}

void ChatServer::handleDeleteSession(const httplib::Request& req, httplib::Response& resp)
{
    const std::string sessionId = req.matches[1].str();
    std::lock_guard<std::mutex> lock(_streamMutex);
    if (_streaming.count(sessionId))
    {
        writeJsonResponse(resp, 409, "回复中，请稍后删除");
        return;
    }
    if (!_chatSDK->hasSession(sessionId))
    {
        writeJsonResponse(resp, 404, "会话不存在");
        return;
    }
    if (!_chatSDK->deleteSession(sessionId))
    {
        writeJsonResponse(resp, 500, "删除会话失败");
        return;
    }
    writeJsonResponse(resp, 200, "已删除会话");
}

void ChatServer::handleSendMessage(const httplib::Request& req, httplib::Response& resp)
{
    std::string sessionId;
    std::string message;
    if (!readMessageRequest(req, resp, sessionId, message))
    {
        return;
    }

    if (!_chatSDK->hasSession(sessionId))
    {
        writeJsonResponse(resp, 404, "会话不存在");
        return;
    }

    const std::string reply = _chatSDK->sendMessage(sessionId, message);
    if (reply.empty())
    {
        writeJsonResponse(resp, 502, "发送失败，请检查会话是否忙碌、模型连接及数据库");
        return;
    }
    Json::Value data;
    data["response"] = reply;
    data["session_id"] = sessionId;
    writeJsonResponse(resp, 200, "已获取模型回复", data);
}

void ChatServer::handleSendMessageStream(const httplib::Request& req, httplib::Response& resp)
{
    std::string sessionId;
    std::string message;
    if (!readMessageRequest(req, resp, sessionId, message))
    {
        return;
    }
    // 只锁住检查和注册阶段，实际生成时不持有这把锁。
    std::lock_guard<std::mutex> lock(_streamMutex);
    if (!_chatSDK->hasSession(sessionId))
    {
        writeJsonResponse(resp, 404, "会话不存在");
        return;
    }
    if (!_streaming.insert(sessionId).second)
    {
        writeJsonResponse(resp, 409, "当前会话正在回复");
        return;
    }
    resp.set_header("Cache-Control", "no-cache");
    resp.set_chunked_content_provider(
        "text/event-stream; charset=utf-8",
        [this, sessionId, message](size_t, httplib::DataSink& sink)
        {
            // JSON 字符串保留模型文本里的换行，SSE 仍然用空行分隔事件。
            auto writeData = [&](const std::string& data)
            {
                const std::string event = "data: " + data + "\n\n";
                return sink.write(event.data(), event.size());
            };
            if (!writeData("\"\""))
            {
                return false;
            }

            bool connected = true;
            Json::StreamWriterBuilder writer;
            writer["indentation"] = "";
            writer["emitUTF8"] = true;
            // SDK 按会话加锁，等待模型时不阻塞其他会话。
            bool success = _chatSDK->sendMessageStream(sessionId, message,
                                                       [&](const std::string& chunk, bool)
                                                       {
                                                           if (chunk.empty())
                                                               return;
                                                           connected =
                                                               writeData(Json::writeString(writer, Json::Value(chunk)));
                                                           if (!connected)
                                                               throw std::runtime_error("浏览器已断开");
                                                       });
            if (!connected)
            {
                return false;
            }
            if (!success)
            {
                const std::string error = "event: error\ndata: 发送失败，请检查会话是否忙碌、模型连接及数据库\n\n";
                if (!sink.write(error.data(), error.size()))
                {
                    return false;
                }
            }
            if (!writeData("[DONE]"))
            {
                return false;
            }
            sink.done();
            return true;
        },
        [this, sessionId](bool)
        {
            // httplib 在响应结束或连接中断时都会释放资源。
            std::lock_guard<std::mutex> lock(_streamMutex);
            _streaming.erase(sessionId);
        });
}
} // namespace core_chat_server
