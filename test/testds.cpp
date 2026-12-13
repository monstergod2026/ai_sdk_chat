#include "../sdk/include/chat_sdk.h"
#include "../sdk/include/sensenova_provider.h"
#include "../sdk/include/ollamaqwenllm.h"
#include <cstdlib>
#include <cstdio>
#include <unistd.h>
#include <future>
#include <gtest/gtest.h>
#include <iostream>
#include <memory>
#include <string>
#include <sys/socket.h>
#include <vector>
// TEST(ChatTest, SenseNovaProvider)
// {
//     Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
//     core_deepseek::SenseNovaProvider ds;
//     std::map<std::string, std::string> model_config;
//     const char* api_key = std::getenv("SENSENOVA_API_KEY");
//     model_config["temperature"] = "0.8";
//     model_config["api_key"] = api_key;
//     model_config["end_point"] = "https://token.sensenova.cn";
//     ASSERT_TRUE(ds.initModel(model_config));
//     Message msg;
//     msg.role = "user";
//     msg.content = "你叫什么名字";

//     string res = ds.sendMessage({msg}, model_config);
//     std::cout << res << std::endl;
// }
// TEST(ChatTestStream, SenseNovaProvider)
// {
//     Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
//     core_deepseek::SenseNovaProvider ds;
//     std::map<std::string, std::string> model_config;
//     const char* api_key = std::getenv("SENSENOVA_API_KEY");
//     model_config["temperature"] = "0.8";
//     model_config["api_key"] = api_key;
//     model_config["end_point"] = "https://token.sensenova.cn";
//     ASSERT_TRUE(ds.initModel(model_config));
//     Message msg;
//     msg.role = "user";
//     msg.content = "你叫什么名字";
//     auto callback = [](const std::string& mes, bool flag)
//     {
//         INFO("chunk : {}", mes);
//         if (flag)
//         {
//             INFO("[DONE]");
//         }
//     };
//     string res = ds.sendMessageStream({msg}, model_config, callback);
//     ASSERT_FALSE(res.empty());
//     std::cout << res << std::endl;
// }

TEST(ChatTest, QwenProvide)
{
    Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
    core_ollama::QwenProvide qwen;
    std::map<std::string, std::string> model_config;
    // const char* api_key = std::getenv("SENSENOVA_API_KEY");
    model_config["temperature"] = "0.8";
    // model_config["api_key"] = api_key;
    model_config["end_point"] = "http://127.0.0.1:11435";
    ASSERT_TRUE(qwen.initModel(model_config));
    Message msg;
    msg.role = "user";
    msg.content = "你叫什么名字";
    string res = qwen.sendMessage({msg}, model_config);
    ASSERT_FALSE(res.empty());
    std::cout << res << std::endl;
}
TEST(ChatTestStream, QwenProvide)
{
    Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
    core_ollama::QwenProvide qwen;
    std::map<std::string, std::string> model_config;
    // const char* api_key = std::getenv("SENSENOVA_API_KEY");
    model_config["temperature"] = "0.8";
    // model_config["api_key"] = api_key;
    model_config["end_point"] = "http://127.0.0.1:11435";
    ASSERT_TRUE(qwen.initModel(model_config));
    Message msg;
    msg.role = "user";
    msg.content = "你叫什么名字";
    auto callback = [](const std::string& mes, bool flag)
    {
        INFO("chunk : {}", mes);
        if (flag)
        {
            INFO("[DONE]");
        }
    };
    string res = qwen.sendMessageStream({msg}, model_config, callback);
    ASSERT_FALSE(res.empty());
    std::cout << res << std::endl;
}

TEST(ChatSDKTest, sendMessage)
{
    Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
    auto sdk = std::make_shared<core_chat_sdk::ChatSDK>();

    auto senseNovaConfig = std::make_shared<ai_sdk_core::ApiConfig>();
    const char* apiKey = std::getenv("SENSENOVA_API_KEY");
    if (!apiKey || !*apiKey)
        apiKey = std::getenv("DEEPSEEK_API_KEY");
    if (apiKey && *apiKey)
    {
        senseNovaConfig->api_key = apiKey;
    }
    senseNovaConfig->model_name = ai_sdk_core::senseNovaModel;
    senseNovaConfig->end_point = "https://token.sensenova.cn";
    senseNovaConfig->max_tokens = 2048;
    senseNovaConfig->temperature = 0.7;

    auto ollamaConfig = std::make_shared<ai_sdk_core::OllamaConfig>();
    ollamaConfig->model_name = "qwen3.5:2b-q4_K_M";
    ollamaConfig->model_desc = "本地部署的 Qwen 模型";
    ollamaConfig->end_point = "http://127.0.0.1:11435";
    ollamaConfig->max_tokens = 2048;
    ollamaConfig->temperature = 0.7;

    std::vector<std::shared_ptr<ai_sdk_core::Config>> modelConfigs{ollamaConfig};
    if (!senseNovaConfig->api_key.empty())
        modelConfigs.push_back(senseNovaConfig);
    ASSERT_TRUE(sdk->initModels(modelConfigs));
    std::string sessionId = sdk->createSession(ollamaConfig->model_name);
    ASSERT_FALSE(sessionId.empty());

    std::string message;
    std::cout << ">>>";
    ASSERT_TRUE(static_cast<bool>(std::getline(std::cin, message)));
    std::string response = sdk->sendMessage(sessionId, message);
    ASSERT_FALSE(response.empty());
    INFO("response : {}", response);

    std::cout << ">>>";
    ASSERT_TRUE(static_cast<bool>(std::getline(std::cin, message)));
    response = sdk->sendMessage(sessionId, message);
    ASSERT_FALSE(response.empty());
    INFO("response : {}", response);

    auto session = sdk->getSession(sessionId);
    ASSERT_NE(session, nullptr);
    for (const auto& entry : session->messages)
    {
        INFO("{}: {}", entry.role, entry.content);
    }
}

// 离线回归测试只使用内存数据库，不会改动真实聊天记录。
TEST(Offline, SessionHistory)
{
    core_session_manager::SessionManager manager(":memory:");
    auto id = manager.createSession("qwen");
    ASSERT_FALSE(id.empty());
    ASSERT_FALSE(manager.createSession("qwen").empty());
    EXPECT_EQ(manager.getSessionList().size(), 2u);
    Message user{"", "user", "你好", 123};
    Message reply{"", "assistant", "你好！", 123};
    ASSERT_TRUE(manager.saveTurn(id, user, reply));
    auto snapshot = manager.getSession(id);
    ASSERT_EQ(snapshot->messages.size(), 2u);
    EXPECT_EQ(snapshot->messages[0].timestamp, 123);
    ASSERT_TRUE(manager.addMessage(id, user));
    EXPECT_EQ(snapshot->messages.size(), 2u);
    EXPECT_EQ(manager.getSessionHistory(id).size(), 3u);
    EXPECT_TRUE(manager.deleteSession(id));
    EXPECT_EQ(manager.getSessionCount(), 1u);
}

TEST(Offline, LazySessionCache)
{
    char path[] = "/tmp/ai-chat-cache-XXXXXX";
    int fd = mkstemp(path);
    ASSERT_GE(fd, 0);
    close(fd);
    std::unique_ptr<char, int (*)(const char*)> cleanup(path, std::remove);
    core_data_manager::DataManager db(path);
    ASSERT_TRUE(db.insertSession({"a", "qwen", 1, 1}));
    ASSERT_TRUE(db.insertSession({"b", "qwen", 1, 1}));
    ASSERT_TRUE(db.insertMessage("a", {"m1", "assistant", "hello", 2}));
    ASSERT_TRUE(db.insertMessage("a", {"m2", "user", "first", 2}));

    core_session_manager::SessionManager manager(path);
    EXPECT_EQ(manager.getSessionCount(), 2u);
    EXPECT_TRUE(manager.hasSession("a"));
    EXPECT_EQ(manager.getSessionList(), (std::vector<std::string>{"a", "b"}));
    auto summaries = manager.getSessionSummaries();
    ASSERT_EQ(summaries.size(), 2u);
    EXPECT_EQ(summaries[0].first_user_message, "first");
    EXPECT_EQ(summaries[0].message_count, 2u);
    EXPECT_EQ(summaries[0].updated_at, 2);
    EXPECT_TRUE(summaries[1].first_user_message.empty());
    EXPECT_TRUE(manager.deleteSession("b"));
    EXPECT_FALSE(manager.deleteSession("b"));

    // 通过另一个连接写入，检查启动和查询列表时是否提前缓存了历史。
    ASSERT_TRUE(db.insertMessage("a", {"m3", "user", "before", 3}));
    auto other = std::async(std::launch::async, [&] { return manager.getSession("a"); });
    auto session = manager.getSession("a");
    auto concurrent = other.get();
    ASSERT_TRUE(session && concurrent);
    EXPECT_EQ(session->turnMutex, concurrent->turnMutex);
    ASSERT_EQ(session->messages.size(), 3u);
    {
        std::lock_guard<std::mutex> busy(*session->turnMutex);
        auto deletion = std::async(std::launch::async, [&] { return manager.deleteSession("a"); });
        EXPECT_FALSE(deletion.get());
    }

    // 首次访问后命中缓存，重新创建管理器才会读到外部追加的消息。
    ASSERT_TRUE(db.insertMessage("a", {"m4", "assistant", "after", 4}));
    EXPECT_EQ(manager.getSessionHistory("a").size(), 3u);
    core_session_manager::SessionManager restarted(path);
    ASSERT_TRUE(restarted.saveTurn("a", {"", "user", "next", 5}, {"", "assistant", "ok", 5}));
    EXPECT_EQ(restarted.getSessionHistory("a").size(), 6u);
    EXPECT_EQ(db.getMessagesBySessionId("a").size(), 6u);
    restarted.clearAllSessions();
    EXPECT_FALSE(restarted.getSession("a"));
    EXPECT_EQ(restarted.getSessionCount(), 0u);
}

TEST(Offline, TransactionAndCascade)
{
    core_data_manager::DataManager db(":memory:");
    ASSERT_TRUE(db.insertSession({"s", "qwen"}));
    Message user{"a", "user", "问题", 123};
    Message reply{"a", "assistant", "回答", 123};
    // 故意让第二条消息的主键冲突，第一条也应该回滚。
    EXPECT_FALSE(db.insertTurn("s", user, reply));
    EXPECT_TRUE(db.getMessagesBySessionId("s").empty());
    reply.id = "b";
    ASSERT_TRUE(db.insertTurn("s", user, reply));
    auto history = db.getMessagesBySessionId("s");
    ASSERT_EQ(history.size(), 2u);
    EXPECT_EQ(history.front().role, "user");
    EXPECT_EQ(db.getSession("s")->updated_at, 123);
    ASSERT_TRUE(db.deleteSession("s"));
    EXPECT_TRUE(db.getMessagesBySessionId("s").empty());
    EXPECT_FALSE(db.getSession("s"));
}

TEST(Offline, SenseNovaName)
{
    core_sensenova::SenseNovaProvider provider;
    EXPECT_EQ(provider.getModelName(), "sensenova-6.8-flash");
    EXPECT_EQ(provider.getModelName(), ai_sdk_core::senseNovaModel);
}

TEST(Offline, ProviderRegistration)
{
    core_llm_manager::LLMManager manager;
    ASSERT_TRUE(manager.registerProvider("qwen", std::make_unique<core_ollama::QwenProvide>()));
    EXPECT_FALSE(manager.initModel("qwen", {}));
    ASSERT_TRUE(manager.initModel("qwen", {{"end_point", "http://127.0.0.1:11435"}}));
    EXPECT_FALSE(manager.registerProvider("qwen", std::make_unique<core_ollama::QwenProvide>()));
    EXPECT_EQ(manager.getAvailableModel().size(), 1u);
}

int main(int argc, char* argv[])
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}