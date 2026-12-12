#include "../include/session_manager.h"
#include <algorithm>
namespace core_session_manager
{
SessionManager::SessionManager(const std::string& dbName)
    : _data_manager(dbName)
{
    INFO("SessionManager initialized");
    //后续修改,一次全部加载还是太浪费性能了
    // 从数据库加载所有会话
    std::vector<std::string> sessionIds = _data_manager.getAllSessionIds();
    for (const auto& sessionId : sessionIds)
    {
        auto session = _data_manager.getSession(sessionId);
        if (session)
        {
            session->model_name = ai_sdk_core::canonicalModel(session->model_name);
            _sessions[sessionId] = session;
            _sessions[sessionId]->messages = std::move(_data_manager.getMessagesBySessionId(sessionId));
        }
    }
    // 删过记录后，剩余条数不一定等于最大序号。跳过已有 ID 的后缀。
    auto sequence = [](const std::string& id) -> int64_t
    {
        int64_t value = 0;
        std::istringstream(id.substr(id.rfind('_') + 1)) >> value;
        return value;
    };
    for (const auto& entry : _sessions)
    {
        _session_counter = std::max(_session_counter, sequence(entry.first));
        for (const auto& msg : entry.second->messages)
            _message_counter = std::max(_message_counter, sequence(msg.id));
    }
}

// 创建新会话. model_name : 模型名称 返回会话id​
std::string SessionManager::createSession(const std::string& model_name)
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string session_id = generateSessionId();
    _sessions[session_id] = std::make_shared<Session>(session_id, model_name);
    INFO("create session {}, model name: {}", session_id, model_name);
    //添加到数据库
    if (!_data_manager.insertSession(*_sessions[session_id]))
    {
        ERR("Failed to insert session {} into database", session_id);
        _sessions.erase(session_id);
        return "";
    }

    return session_id;
}
// 获取具体会话，通过会话id获取. session_id : 会话id 返回会话指针​
std::shared_ptr<Session> SessionManager::getSession(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_sessions.find(session_id) == _sessions.end())
    {
        //没有就一定没有 开始就从数据库加载
        return nullptr;
    }
    INFO("get session {}", session_id);
    // 返回快照，调用者在锁外读取时不会与写消息的线程争用同一个 vector。
    return std::make_shared<Session>(*_sessions.at(session_id));
}
// 添加消息到会话. session_id : 会话id, message : 消息 返回是否添加成功​
bool SessionManager::addMessage(const std::string& session_id, const Message& message)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_sessions.find(session_id) == _sessions.end())
    {
        return false;
    }
    Message msg = message;
    msg.id = generateMessageId();

    _sessions[session_id]->messages.push_back(msg);
    //添加到数据库
    if (!_data_manager.insertMessage(session_id, msg))
    {
        ERR("Failed to insert message {} into database", msg.id);
        _sessions[session_id]->messages.pop_back();
        return false;
    }
    _sessions[session_id]->updated_at = msg.timestamp;
    INFO("add message {} to session {}", msg.id, session_id);
    return true;
}
// 模型完整回复后再保存一轮，避免失败时留下半条聊天记录。
bool SessionManager::saveTurn(const std::string& id, Message user, Message assistant)
{
    std::lock_guard<std::mutex> lock(_mutex);
    auto it = _sessions.find(id);
    if (it == _sessions.end())
        return false;

    user.id = generateMessageId();
    assistant.id = generateMessageId();
    if (!_data_manager.insertTurn(id, user, assistant))
        return false;

    it->second->updated_at = assistant.timestamp;
    it->second->messages.push_back(std::move(user));
    it->second->messages.push_back(std::move(assistant));
    return true;
}

// 获取会话历史，即获取具体某次会话的所有消息. session_id : 会话id 返回消息列表​
std::vector<Message> SessionManager::getSessionHistory(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_sessions.find(session_id) == _sessions.end())
    {
        return {};
    }
    return _sessions[session_id]->messages;
}

// 获取会话列表 返回会话列表​
std::vector<std::string> SessionManager::getSessionList() const
{
    std::lock_guard<std::mutex> lock(_mutex);

    // unordered_map 不能直接 sort。同一秒更新的会话也要全部保留。
    std::vector<std::string> session_ids;
    session_ids.reserve(_sessions.size());
    for (const auto& entry : _sessions)
        session_ids.push_back(entry.first);
    std::sort(session_ids.begin(), session_ids.end(), [this](const auto& a, const auto& b)
    {
        auto left = _sessions.at(a)->updated_at;
        auto right = _sessions.at(b)->updated_at;
        return left == right ? a > b : left > right;
    });
    return session_ids;
}

// 删除会话. session_id : 会话id 返回是否删除成功​
bool SessionManager::deleteSession(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_sessions.find(session_id) == _sessions.end())
    {
        INFO("session {} not found", session_id);
        return false;
    }
    INFO("delete session {}", session_id);
    //删除数据库中的会话和消息
    if (!_data_manager.deleteSession(session_id))
    {
        ERR("Failed to delete messages for session: {}", session_id);
        return false;
    }
    _sessions.erase(session_id);
    return true;
}
// 更新会话时间戳. session_id : 会话id​
void SessionManager::updateSessionTimestamp(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_sessions.find(session_id) == _sessions.end())
    {
        return;
    }

    _sessions[session_id]->updated_at = time(nullptr);
    //更新会话的更新时间戳
    INFO("update session {} timestamp", session_id);
    if (!_data_manager.updateSessionTimestamp(session_id, _sessions[session_id]->updated_at))
    {
        ERR("Failed to update session {} timestamp in database", session_id);
        return;
    }
}
// 清空所有会话​
void SessionManager::clearAllSessions()
{
    std::lock_guard<std::mutex> lock(_mutex);
    INFO("clear all sessions");
    //清空数据库中的会话和消息
    //由于设置了级联删除，删除会话时会自动删除相关消息
    if (!_data_manager.clearAllSessions())
    {
        ERR("Failed to clear all sessions in database");
        return;
    }
    _sessions.clear();
}
// 获取会话总数 返回会话总数​
size_t SessionManager::getSessionCount() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _sessions.size();
}

// 生成唯一会话id 返回会话id​
std::string SessionManager::generateSessionId()
{
    // 调用者已持有 _mutex，同一线程不能重复加锁。
    ++_session_counter;
    // 会话id格式：session_时间戳_会话计数​
    std::ostringstream os;
    os << "session_" << time(nullptr) << "_" << std::setfill('0') << std::setw(8) << _session_counter;
    return os.str();
}
// 生成唯一消息id 返回消息id​
std::string SessionManager::generateMessageId()
{
    // 与 generateSessionId 一样，由调用者加锁。
    ++_message_counter;
    // 消息id格式：msg_时间戳_消息计数​
    std::ostringstream os;
    os << "msg_" << time(nullptr) << "_" << std::setfill('0') << std::setw(8) << _message_counter;
    return os.str();
}
} // namespace core_session_manager
