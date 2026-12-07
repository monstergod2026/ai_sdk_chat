#include "../sdk/include/deepseekllm.h"
#include "../sdk/include/ollamaqwenllm.h"
#include <gtest/gtest.h>
#include <string>
#include <sys/socket.h>
#include <vector>
// TEST(ChatTest, DSProvide)
// {
//     Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
//     core_deepseek::DSProvide ds;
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
// TEST(ChatTestStream, DSProvide)
// {
//     Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
//     core_deepseek::DSProvide ds;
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

TEST(ChatTest, Ollamaqwen)
{
    Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
    core_ollama::Ollamaqwen qwen;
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
TEST(ChatTestStream, Ollamaqwen)
{
    Logger::init_logger("chat", "chat.txt", spdlog::level::debug);
    core_ollama::Ollamaqwen qwen;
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

int main(int argc, char* argv[])
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}