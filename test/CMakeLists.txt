cmake_minimum_required(VERSION 3.16)
project(ChatTest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
find_package(GTest REQUIRED)
# 单独构建这个目录时才需要引入 SDK。
if(NOT TARGET ai_chat_sdk)
    add_subdirectory(../sdk ai_chat_sdk)
endif()

add_executable(chat_test testds.cpp)
target_link_libraries(chat_test PRIVATE ai_chat_sdk GTest::gtest)

# SQLite 练习程序自带 main，单独构建。
find_package(SQLite3 REQUIRED)
add_executable(sqlite_test testsqlite.cpp)
target_link_libraries(sqlite_test PRIVATE SQLite::SQLite3)

# 原来的聊天测试依赖真实模型和终端输入，CTest 只跑离线用例。
if(BUILD_TESTING)
    add_test(NAME chat_offline COMMAND chat_test --gtest_filter=Offline.*)
    set_tests_properties(chat_offline PROPERTIES TIMEOUT 30)
endif()
