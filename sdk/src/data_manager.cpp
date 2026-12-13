#include "../include/data_manager.h"
#include "../include/util/logger.h"
#include <sqlite3.h>
#include <stdexcept>
// sqlite3整体使用 简单介绍 两种方式
//  假设 一条语句 string sql = "INSERT INTO sessions (id, model_name, created_at, updated_at) VALUES (?, ?, ?, ?);";
// 第一种 使用sqlite_exec 执行sql语句 适合简单的sql语句
// 使用sqlite3_exec(_db, sql.c_str(), nullptr, nullptr, nullptr); 不过自己要把值补充完整
//第二种 使用sqlite3_prepare_v2->sqlite3_step->sqlite3_finalize 适合复杂的sql语句 具有可复用性
// sqlite_stmt* stmt;建立一个stmt对象
// sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) 预处理sql语句
// sqlite3_bind_text(stmt, 1, session.id.c_str(), -1, SQLITE_TRANSIENT);绑定参数
// sqlite3_step(stmt) != SQLITE_DONE) 执行sql语句
// 如果是多值返回 则需要while (sqlite3_step(stmt) == SQLITE_ROW) 循环获取每一行数据
// sqlite3_column_text(stmt, 0) 获取第一列数据
// sqlite3_finalize(stmt) != SQLITE_OK) 释放stmt对象

//所以下面全是模板 只要会sql语法即可
//顺带说一下c++11的类型转化问题
// static_cast：编译期可判定的类型转换，不做运行时检查
//   - 算术类型互转、整型↔枚举
//   - 类层次向上转型（派生→基）
//   - void* ↔ 对象指针
//   - 有转换构造/转换运算符的类
// int a = 10; double b = static_cast<double>(a);

// dynamic_cast：多态类型的运行时安全转型，失败返回 nullptr（引用则抛 bad_cast）
//   - 向下转型（基→派生）、交叉转换（多继承兄弟类）
//   - 要求源类型是多态（有虚函数），且 RTTI 开启
// if (auto* d = dynamic_cast<Derived*>(basePtr)) { d->foo(); }

// reinterpret_cast：重新解释位模式，不做任何检查或调整
//   - 指针 ↔ 指针（不同对象类型）、指针 ↔ 整数
//   - 最危险，只在确实要按另一种类型看内存时用
// uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);

// const_cast：只增删 const / volatile 限定，不改变底层类型
//   - 仅在原对象非 const 时，去 const 后写入才合法
// char* cstr = const_cast<char*>(std::string("x").c_str());  // 这里就是 UB 了，别照抄

namespace core_data_manager
{
DataManager::DataManager(const std::string& db_name)
    : _db_name(db_name)
{
    int rc = sqlite3_open(_db_name.c_str(), &_db);
    if (rc != SQLITE_OK || !initDatabase())
    {
        std::string error = sqlite3_errmsg(_db);
        sqlite3_close(_db);
        _db = nullptr;
        throw std::runtime_error("数据库初始化失败: " + error);
    }
    INFO("Opened database successfully: {}", _db_name);
}
DataManager::~DataManager()
{
    if (_db)
    {
        sqlite3_close(_db);
        _db = nullptr;
        INFO("Closed database successfully: {}", _db_name);
    }
}
// Session相关操作​
// 插入新会话​
bool DataManager::insertSession(const Session& session)
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string sql = "INSERT INTO sessions (id, model_name, created_at, updated_at) VALUES (?, ?, ?, ?);";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    sqlite3_bind_text(stmt, 1, session.id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, session.model_name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 3, static_cast<int64_t>(session.created_at));
    sqlite3_bind_int64(stmt, 4, static_cast<int64_t>(session.updated_at));
    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        ERR("Failed to execute statement: {}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    return true;
}
// 获取指定会话​
std::shared_ptr<Session> DataManager::getSession(const std::string& sessionId) const
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string sql = "SELECT id, model_name, created_at, updated_at FROM sessions WHERE id = ?;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return nullptr;
    }
    sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
    std::shared_ptr<Session> session = nullptr;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        session = std::make_shared<Session>(
            reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)),
            reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1)),
            static_cast<time_t>(sqlite3_column_int64(stmt, 2)),
            static_cast<time_t>(sqlite3_column_int64(stmt, 3)));
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return nullptr;
    }
    return session;
}
// 更新指定会话的时间戳​
bool DataManager::updateSessionTimestamp(const std::string& sessionId, time_t timestamp)
{
    std::lock_guard<std::mutex> lock(_mutex);
    return updateTimestampUnlocked(sessionId, timestamp);
}

bool DataManager::updateTimestampUnlocked(const std::string& sessionId, time_t timestamp)
{
    std::string sql = "UPDATE sessions SET updated_at = ? WHERE id = ?;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    sqlite3_bind_int64(stmt, 1, static_cast<int64_t>(timestamp));
    sqlite3_bind_text(stmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        ERR("Failed to execute statement: {}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    return true;
}
// 删除指定会话，注意：会话删除后，该会话下管理的历史消息也要同步删除​
bool DataManager::deleteSession(const std::string& sessionId)
{
    std::lock_guard<std::mutex> lock(_mutex);
    //级联删除会话时，messages表中与该会话相关的消息也会被删除
    std::string sql = "DELETE FROM sessions WHERE id = ?;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        ERR("Failed to execute statement: {}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    return sqlite3_changes(_db) != 0;
}
// 获取所有会话id​
std::vector<std::string> DataManager::getAllSessionIds() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::vector<std::string> sessionIds;
    std::string sql = "SELECT id FROM sessions ORDER BY updated_at DESC, id DESC;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return sessionIds;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        sessionIds.push_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0))); //使用reinterpret_cast
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return sessionIds;
    }
    return sessionIds;
}
std::vector<ai_sdk_core::SessionSummary> DataManager::getSessionSummaries() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    // 用索引统计条数，正文只取第一条用户消息，与历史接口的排序一致。
    const char* sql = R"SQL(
        SELECT s.id, s.model_name, s.created_at, s.updated_at,
               (SELECT COUNT(*) FROM messages WHERE session_id = s.id),
               COALESCE((SELECT content FROM messages WHERE session_id = s.id AND role = 'user'
                         ORDER BY timestamp, rowid LIMIT 1), '')
        FROM sessions s ORDER BY s.updated_at DESC, s.id DESC
    )SQL";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare summaries: {}", sqlite3_errmsg(_db));
        return {};
    }
    std::vector<ai_sdk_core::SessionSummary> result;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        result.push_back({reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)),
                          reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1)),
                          static_cast<time_t>(sqlite3_column_int64(stmt, 2)),
                          static_cast<time_t>(sqlite3_column_int64(stmt, 3)),
                          static_cast<size_t>(sqlite3_column_int64(stmt, 4)),
                          reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5))});
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to read summaries: {}", sqlite3_errmsg(_db));
        return {};
    }
    return result;
}
// 获取所有会话信息​
std::vector<std::shared_ptr<Session>> DataManager::getAllSessions() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::vector<std::shared_ptr<Session>> sessions;
    std::string sql = "SELECT id, model_name, created_at, updated_at FROM sessions;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return sessions;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        auto session = std::make_shared<Session>(
            reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)),
            reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1)),
            static_cast<time_t>(sqlite3_column_int64(stmt, 2)),
            static_cast<time_t>(sqlite3_column_int64(stmt, 3)));
        sessions.push_back(session);
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return sessions;
    }
    return sessions;
}
// 删除所有会话​
bool DataManager::clearAllSessions()
{
    std::lock_guard<std::mutex> lock(_mutex);
    //级联删除会话时，messages表中与该会话相关的消息也会被删除
    std::string deleteSessionsSql = "DELETE FROM sessions;";
    if (!executeSQL(deleteSessionsSql))
    {
        ERR("Failed to delete all sessions.");
        return false;
    }
    return true;
}
// 获取所有会话个数​
size_t DataManager::getSessionCount() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string sql = "SELECT COUNT(*) FROM sessions;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return 0;
    }
    size_t count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        count = static_cast<size_t>(sqlite3_column_int64(stmt, 0));
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return 0;
    }
    return count;
}
// Message相关操作​
bool DataManager::insertMessage(const std::string& sessionId, const Message& message)
{
    std::lock_guard<std::mutex> lock(_mutex);
    // 列表直接读库，单条写入也要同步更新排序时间。
    if (!executeSQL("BEGIN IMMEDIATE;"))
        return false;
    if (insertMessageUnlocked(sessionId, message) && updateTimestampUnlocked(sessionId, message.timestamp) &&
        executeSQL("COMMIT;"))
        return true;
    executeSQL("ROLLBACK;");
    return false;
}

bool DataManager::insertTurn(const std::string& id, const Message& user, const Message& assistant)
{
    std::lock_guard<std::mutex> lock(_mutex);
    // 两条消息和更新时间一起提交，任何一步失败都回滚。
    if (!executeSQL("BEGIN IMMEDIATE;"))
        return false;
    if (insertMessageUnlocked(id, user) && insertMessageUnlocked(id, assistant) &&
        updateTimestampUnlocked(id, assistant.timestamp) && executeSQL("COMMIT;"))
        return true;
    executeSQL("ROLLBACK;");
    return false;
}

bool DataManager::insertMessageUnlocked(const std::string& sessionId, const Message& message)
{
    std::string sql = "INSERT INTO messages (id, session_id, role, content, timestamp) VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    sqlite3_bind_text(stmt, 1, message.id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, message.role.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, message.content.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 5, static_cast<int64_t>(message.timestamp));
    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        ERR("Failed to execute statement: {}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    return true;
}
// 获取指定会话的历史消息​
std::vector<Message> DataManager::getMessagesBySessionId(const std::string& sessionId) const
{
    std::vector<Message> messages;
    if (!loadMessages(sessionId, messages))
        return {};
    return messages;
}

bool DataManager::loadMessages(const std::string& sessionId, std::vector<Message>& result) const
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string sql = "SELECT * FROM messages WHERE session_id = ? ORDER BY timestamp ASC, rowid ASC;";
    std::vector<Message> messages;
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        Message message;
        message.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        message.role = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        message.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        message.timestamp = sqlite3_column_int64(stmt, 4);
        messages.push_back(message);
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    result = std::move(messages);
    return true;
}
// 删除指定会话的历史消息​
bool DataManager::deleteMessagesBySessionId(const std::string& sessionId)
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::string sql = "DELETE FROM messages WHERE session_id = ?;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        ERR("Failed to prepare statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        ERR("Failed to execute statement: {}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK)
    {
        ERR("Failed to finalize statement: {}", sqlite3_errmsg(_db));
        return false;
    }
    return true;
}

// 初始化数据库（创建表）​
bool DataManager::initDatabase()
{
    // sessions表 ID 模型名字 创建时间 更新时间​
    // SQLite 必须针对每个连接启用外键，删除会话才会级联删除消息。
    if (!executeSQL("PRAGMA foreign_keys = ON;"))
        return false;
    const std::string createSessionTable = "CREATE TABLE IF NOT EXISTS sessions ("
                                           "id TEXT PRIMARY KEY, "
                                           "model_name TEXT NOT NULL, "
                                           "created_at INTEGER NOT NULL,"
                                           "updated_at INTEGER NOT NULL);";

    if (!executeSQL(createSessionTable))
    {
        ERR("Failed to create sessions table.");
        return false;
    }

    // messages表 ID 会话ID 角色 内容 时间戳​  外键sessions_ID
    const std::string createMessageTable =
        "CREATE TABLE IF NOT EXISTS messages ("
        "id TEXT PRIMARY KEY, "
        "session_id "
        "TEXT NOT NULL, "
        "role TEXT NOT NULL, "
        "content TEXT NOT NULL, "
        "timestamp INTEGER NOT NULL, "
        "FOREIGN KEY(session_id) REFERENCES sessions(id) ON DELETE CASCADE); "; //加上级联删除
    if (!executeSQL(createMessageTable))
    {
        ERR("Failed to create messages table.");
        return false;
    }
    if (!executeSQL("CREATE INDEX IF NOT EXISTS idx_messages_session_time ON messages(session_id, timestamp);"))
        return false;
    INFO("Database initialized successfully.");
    return true;
}
// 执行SQL语句的工具函数​
bool DataManager::executeSQL(const std::string& sql)
{
    return sqlite3_exec(_db, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK;
}
} // namespace core_data_manager