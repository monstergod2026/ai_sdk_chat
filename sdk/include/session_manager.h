#include "../include/util/logger.h"
#include "comm.h"
#include "data_manager.h"
#include <atomic>
#include <iomanip>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>
#pragma once
namespace core_session_manager
{
using ai_sdk_core::Message;
using ai_sdk_core::Session;
using namespace core_data_manager;
using namespace core_logger;
class SessionManager
{
public:
    //初始化
    explicit SessionManager(const std::string& dbName = "chat_sessions.db");
    // 创建新会话. model_name : 模型名称 返回会话id​
    std::string createSession(const std::string& model_name);
    // 获取具体会话，通过会话id获取. session_id : 会话id 返回会话指针​
    std::shared_ptr<Session> getSession(const std::string& session_id);
    // 添加消息到会话. session_id : 会话id, message : 消息 返回是否添加成功​
    bool addMessage(const std::string& session_id, const Message& message);
    bool saveTurn(const std::string& id, Message user, Message assistant);
    // 获取会话历史，即获取具体某次会话的所有消息. session_id : 会话id 返回消息列表​
    std::vector<Message> getSessionHistory(const std::string& session_id);
    // 获取会话列表 返回会话列表​
    std::vector<std::string> getSessionList() const;
    // 删除会话. session_id : 会话id 返回是否删除成功​
    bool deleteSession(const std::string& session_id);
    // 更新会话时间戳. session_id : 会话id​
    void updateSessionTimestamp(const std::string& session_id);
    // 清空所有会话​
    void clearAllSessions();
    // 获取会话总数 返回会话总数​
    size_t getSessionCount() const;

private:
    // 生成唯一会话id 返回会话id​
    std::string generateSessionId();
    // 生成唯一消息id 返回消息id​
    std::string generateMessageId();

private:
    // 管理所有会话，key为session_id, value为会话指针​
    std::unordered_map<std::string, std::shared_ptr<Session>> _sessions;
    // mutable修饰，因为const成员函数中可能会修改所的状态
    mutable std::mutex _mutex; // 在const成员函数中，可能会修改所的状态，因此需要
    // 序号只用于生成 ID，会话数量直接看 _sessions.size()。
    int64_t _message_counter = 0;
    int64_t _session_counter = 0;
    DataManager _data_manager;                     // 数据管理器，用于操作数据库​
};
} // namespace core_session_manager