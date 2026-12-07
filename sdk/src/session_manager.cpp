#include "../include/session_manager.h"
namespace core_session_manager
{

// 创建新会话. model_name : 模型名称 返回会话id​
std::string SessionManager::createSession(const std::string& model_name)
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string session_id = generateSessionId();
    _sessions[session_id] = std::make_shared<Session>(session_id, model_name);
    _sessions[session_id]->created_at = time(nullptr);
    INFO("create session {}, model name: {}", session_id, model_name);
    return session_id;
}
// 获取具体会话，通过会话id获取. session_id : 会话id 返回会话指针​
std::shared_ptr<Session> SessionManager::getSession(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_sessions.find(session_id) == _sessions.end())
    {
        return nullptr;
    }
    INFO("get session {}", session_id);
    return _sessions[session_id];
}
// 添加消息到会话. session_id : 会话id, message : 消息 返回是否添加成功​
bool SessionManager::addMessage(const std::string& session_id, const Message& message)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_sessions.find(session_id) == _sessions.end())
    {
        return false;
    }
    Message msg;
    msg.role = message.role;
    msg.content = message.content;
    msg.id = generateMessageId();

    _sessions[session_id]->messages.push_back(msg);
    _sessions[session_id]->updated_at = time(nullptr);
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

    // 按更新时间排序
    std::unordered_map<time_t, std::shared_ptr<Session>> _sort;
    _sort.reserve(_sessions.size());
    for (const auto& session : _sessions)
    {
        _sort[session.second->updated_at] = session.second;
    }
    std::sort(_sort.begin(), _sort.end(), [](const auto& a, const auto& b) { return a.first > b.first; });

    std::vector<std::string> session_ids;
    session_ids.reserve(_sort.size());
    for (const auto& session : _sort)
    {
        session_ids.push_back(session.second->id);
    }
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
}
// 清空所有会话​
void SessionManager::clearAllSessions()
{
    std::lock_guard<std::mutex> lock(_mutex);
    INFO("clear all sessions");
    _sessions.clear();
}
// 获取会话总数 返回会话总数​
size_t SessionManager::getSessionCount() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _session_counter.load();
}

// 生成唯一会话id 返回会话id​
std::string SessionManager::generateSessionId()
{
    std::lock_guard<std::mutex> lock(_mutex);
    _session_counter.fetch_add(1);
    // 会话id格式：session_时间戳_会话计数​
    std::ostringstream os;
    os << "session_" << time << "_" << std::setfill('0') << std::setw(8) << _session_counter;
    return os.str();
}
// 生成唯一消息id 返回消息id​
std::string SessionManager::generateMessageId()
{
    std::lock_guard<std::mutex> lock(_mutex);
    _message_counter.fetch_add(1);
    // 消息id格式：msg_时间戳_消息计数​
    std::ostringstream os;
    os << "msg_" << time << "_" << std::setfill('0') << std::setw(8) << _message_counter;
    return os.str();
}
} // namespace core_session_manager
