#include "../sdk/include/chat_sdk.h"
#include "../sdk/include/sensenova_provider.h"
#include "../sdk/include/ollamaqwenllm.h"
#include <cstdlib>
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
//     const char* api_key = std::getenv("DEEPSEEK_API_KEY");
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
//     const char* api_key = std::getenv("DEEPSEEK_API_KEY");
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
    // const char* api_key = std::getenv("DEEPSEEK_API_KEY");
    model_config["temperature"] = "0.8";
    // model_config["api_key"] = api_key;
    model_config["end_point"] = "http://127.0.0.1:11435";
    ASSERT_TRUE(qwen.initModel(model_config));
    Message msg;
    msg.role = "user";
    msg.content = "你叫什么名字";
    string res = qwen.sendMessage({msg}, model_config);
    std::cout << res << std::endl;
}
TEST(ChatTestStream, QwenProvide)
{
    Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
    core_ollama::QwenProvide qwen;
    std::map<std::string, std::string> model_config;
    // const char* api_key = std::getenv("DEEPSEEK_API_KEY");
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

    auto deepseekConfig = std::make_shared<ai_sdk_core::ApiConfig>();
    if (const char* apiKey = std::getenv("DEEPSEEK_API_KEY"))
    {
        deepseekConfig->api_key = apiKey;
    }
    deepseekConfig->model_name = "deepseek_chat";
    deepseekConfig->end_point = "https://token.sensenova.cn";
    deepseekConfig->max_tokens = 2048;
    deepseekConfig->temperature = 0.7;

    auto ollamaConfig = std::make_shared<ai_sdk_core::OllamaConfig>();
    ollamaConfig->model_name = "qwen3.5:2b-q4_K_M";
    ollamaConfig->model_desc = "本地部署的 Qwen 模型";
    ollamaConfig->end_point = "http://127.0.0.1:11435";
    ollamaConfig->max_tokens = 2048;
    ollamaConfig->temperature = 0.7;

    std::vector<std::shared_ptr<ai_sdk_core::Config>> modelConfigs{deepseekConfig, ollamaConfig};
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

int main(int argc, char* argv[])
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}