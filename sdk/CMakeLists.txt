cmake_minimum_required(VERSION 3.16)
project(ChatSDK LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(jsoncpp CONFIG REQUIRED)
find_package(spdlog REQUIRED)

add_library(ai_chat_sdk
    src/chat_sdk.cpp
    src/data_manager.cpp
    src/llm_manager.cpp
    src/ollamaqwenllm.cpp
    src/sensenova_provider.cpp
    src/session_manager.cpp
    src/util/logger.cpp
)

# 公共头文件也用到 httplib，所有调用方必须使用相同的 HTTPS 编译选项。
target_include_directories(ai_chat_sdk PUBLIC include)
target_compile_definitions(ai_chat_sdk PUBLIC CPPHTTPLIB_OPENSSL_SUPPORT)
target_link_libraries(ai_chat_sdk PUBLIC
    Threads::Threads OpenSSL::SSL OpenSSL::Crypto SQLite::SQLite3 JsonCpp::JsonCpp spdlog::spdlog
)
