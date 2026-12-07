cmake_minimum_required(VERSION 3.16)
project(ChatTest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# set(CMAKE_BUILD_TYPE Debug)
find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
# find_package(SQLite3 REQUIRED)
find_package(GTest REQUIRED)
find_package(fmt REQUIRED)
find_package(spdlog REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(JSONCPP REQUIRED IMPORTED_TARGET jsoncpp)
add_executable(
chat_test testds.cpp 
${CMAKE_CURRENT_SOURCE_DIR}/../sdk/src/deepseekllm.cpp 
${CMAKE_CURRENT_SOURCE_DIR}/../sdk/src/util/logger.cpp
${CMAKE_CURRENT_SOURCE_DIR}/../sdk/src/ollamaqwenllm.cpp 
)
target_compile_definitions(chat_test PRIVATE CPPHTTPLIB_OPENSSL_SUPPORT)
target_include_directories(chat_test PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../sdk/include)
target_link_libraries(chat_test PRIVATE
   fmt::fmt spdlog::spdlog PkgConfig::JSONCPP GTest::gtest OpenSSL::SSL
    OpenSSL::Crypto Threads::Threads)

# target_link_libraries(chat_test PRIVATE chat_test)