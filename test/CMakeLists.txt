cmake_minimum_required(VERSION 3.16)
project(ChatTest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(GTest REQUIRED)
add_subdirectory(../sdk ai_chat_sdk)

add_executable(chat_test testds.cpp)
target_link_libraries(chat_test PRIVATE ai_chat_sdk GTest::gtest)
