#include "../include/session_manager.h"
#include <chrono>
namespace core_session_manager
{
SessionManager::SessionManager(const std::string& dbName)
    : _data_manager(dbName)
{
    // 用微秒时间作为序号起点，重启时无需遍历旧消息来恢复计数。
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    _session_counter = _message_counter = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
    INFO("SessionManager initialized");
}

std::shared_ptr<Session> SessionManager::loadSessionLocked(const std::string& id)
{
    auto it = _sessions.find(id);
    if (it != _sessions.end())
        return it->second;

    auto session = _data_manager.getSession(id);
    if (!session || !_data_manager.loadMessages(id, session->messages))
        return nullptr;

    // 完整加载后才发布，所有快照共享同一把会话锁。
    _sessions.emplace(id, session);
    return session;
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
    auto session = loadSessionLocked(session_id);
    // 在锁内复制快照，避免调用方读取时遇到并发写入。
    return session ? std::make_shared<Session>(*session) : nullptr;
}
// 添加消息到会话. session_id : 会话id, message : 消息 返回是否添加成功​
bool SessionManager::addMessage(const std::string& session_id, const Message& message)
{
    std::lock_guard<std::mutex> lock(_mutex);
    auto session = loadSessionLocked(session_id);
    if (!session)
        return false;
    Message msg = message;
    msg.id = generateMessageId();

    if (!_data_manager.insertMessage(session_id, msg))
    {
        ERR("Failed to insert message {} into database", msg.id);
        return false;
    }
    session->updated_at = msg.timestamp;
    session->messages.push_back(std::move(msg));
    INFO("add message {} to session {}", msg.id, session_id);
    return true;
}
// 模型完整回复后再保存一轮，避免失败时留下半条聊天记录。
bool SessionManager::saveTurn(const std::string& id, Message user, Message assistant)
{
    std::lock_guard<std::mutex> lock(_mutex);
    auto session = loadSessionLocked(id);
    if (!session)
        return false;

    user.id = generateMessageId();
    assistant.id = generateMessageId();
    if (!_data_manager.insertTurn(id, user, assistant))
        return false;

    session->updated_at = assistant.timestamp;
    session->messages.push_back(std::move(user));
    session->messages.push_back(std::move(assistant));
    return true;
}

// 获取会话历史，即获取具体某次会话的所有消息. session_id : 会话id 返回消息列表​
std::vector<Message> SessionManager::getSessionHistory(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    auto session = loadSessionLocked(session_id);
    return session ? session->messages : std::vector<Message>{};
}

std::vector<std::string> SessionManager::getSessionList() const
{
    return _data_manager.getAllSessionIds();
}

std::vector<ai_sdk_core::SessionSummary> SessionManager::getSessionSummaries() const
{
    return _data_manager.getSessionSummaries();
}

bool SessionManager::hasSession(const std::string& id) const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _sessions.count(id) || _data_manager.getSession(id) != nullptr;
}

bool SessionManager::deleteSession(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    // 未打开的会话可直接删除。已打开的会话若在回复中，不能删除。
    auto it = _sessions.find(session_id);
    auto session = it == _sessions.end() ? nullptr : it->second;
    std::unique_lock<std::mutex> turn;
    if (session)
    {
        turn = std::unique_lock<std::mutex>(*session->turnMutex, std::try_to_lock);
        if (!turn.owns_lock())
            return false;
    }
    if (!_data_manager.deleteSession(session_id))
        return false;
    _sessions.erase(session_id);
    return true;
}

void SessionManager::updateSessionTimestamp(const std::string& session_id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    const auto now = time(nullptr);
    if (!_data_manager.updateSessionTimestamp(session_id, now))
        return;
    auto it = _sessions.find(session_id);
    if (it != _sessions.end())
        it->second->updated_at = now;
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
    return _data_manager.getSessionCount();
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
