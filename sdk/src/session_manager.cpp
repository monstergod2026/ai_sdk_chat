#include "../include/session_manager.h"
namespace core_session_manager
{
SessionManager::SessionManager()
    : _data_manager("chat_sessions.db")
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
            _sessions[sessionId] = session;
            _sessions[sessionId]->messages = std::move(_data_manager.getMessagesBySessionId(sessionId));
        }
    }
    // 初始化会话计数器
    _session_counter.store(_sessions.size());
    // 初始化消息计数器
    size_t totalMessages = 0;
    for (const auto& session : _sessions)
    {
        totalMessages += session.second->messages.size();
    }
    _message_counter.store(totalMessages);
}

// 创建新会话. model_name : 模型名称 返回会话id​
std::string SessionManager::createSession(const std::string& model_name)
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string session_id = generateSessionId();
    _sessions[session_id] = std::make_shared<Session>(session_id, model_name);
    _sessions[session_id]->created_at = time(nullptr);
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
    //添加到数据库
    if (!_data_manager.insertMessage(session_id, msg))
    {
        ERR("Failed to insert message {} into database", msg.id);
        _sessions[session_id]->messages.pop_back();
        return false;
    }
    INFO("add message {} to session {}", msg.id, session_id);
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
    INFO("delete session {}", session_id);
    //删除数据库中的会话和消息
    if (!_data_manager.deleteMessagesBySessionId(session_id))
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
    _session_counter.store(0);
    _message_counter.store(0);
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
    os << "session_" << time(nullptr) << "_" << std::setfill('0') << std::setw(8) << _session_counter;
    return os.str();
}
// 生成唯一消息id 返回消息id​
std::string SessionManager::generateMessageId()
{
    std::lock_guard<std::mutex> lock(_mutex);
    _message_counter.fetch_add(1);
    // 消息id格式：msg_时间戳_消息计数​
    std::ostringstream os;
    os << "msg_" << time(nullptr) << "_" << std::setfill('0') << std::setw(8) << _message_counter;
    return os.str();
}
} // namespace core_session_manager
