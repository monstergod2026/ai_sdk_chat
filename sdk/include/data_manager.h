#pragma once
#include "../include/util/logger.h"
#include "comm.h"
#include <iostream>
#include <memory>
#include <mutex>
#include <sqlite3.h>
namespace core_data_manager
{
using ai_sdk_core::Message;
using ai_sdk_core::Session;
class DataManager
{
public:
    DataManager(const std::string& db_name);
    ~DataManager();
    // Session相关操作​
    // 插入新会话​
    bool insertSession(const Session& session);
    // 获取指定会话​
    std::shared_ptr<Session> getSession(const std::string& sessionId) const;
    // 更新指定会话的时间戳​
    bool updateSessionTimestamp(const std::string& sessionId, time_t timestamp);
    // 删除指定会话，注意：会话删除后，该会话下管理的历史消息也要同步删除​
    bool deleteSession(const std::string& sessionId);
    // 获取所有会话id​
    std::vector<std::string> getAllSessionIds() const;
    std::vector<ai_sdk_core::SessionSummary> getSessionSummaries() const;
    // 获取所有会话信息​
    std::vector<std::shared_ptr<Session>> getAllSessions() const;
    // 删除所有会话​
    bool clearAllSessions();
    // 获取所有会话个数​
    size_t getSessionCount() const;
    // Message相关操作​
    bool insertMessage(const std::string& sessionId, const Message& message);
    bool insertTurn(const std::string& id, const Message& user, const Message& assistant);
    // 获取指定会话的历史消息​
    std::vector<Message> getMessagesBySessionId(const std::string& sessionId) const;
    // 区分查询失败和真正的空历史，避免缓存不完整的数据。
    bool loadMessages(const std::string& id, std::vector<Message>& messages) const;
    // 删除指定会话的历史消息​
    bool deleteMessagesBySessionId(const std::string& sessionId);

private:
    // 初始化数据库（创建表）​
    bool initDatabase();
    bool insertMessageUnlocked(const std::string& id, const Message& message);
    bool updateTimestampUnlocked(const std::string& id, time_t timestamp);
    // 执行SQL语句的工具函数​
    bool executeSQL(const std::string& sql);

private:
    sqlite3* _db;
    std::string _db_name;
    // mutable关键字允许在const成员函数中修改这个互斥锁，用于线程安全​
    mutable std::mutex _mutex;
};
} // namespace core_data_manager