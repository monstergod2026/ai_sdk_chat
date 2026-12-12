cmake_minimum_required(VERSION 3.16)
project(ChatServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(gflags REQUIRED)
# 单独构建这个目录时才需要引入 SDK。
if(NOT TARGET ai_chat_sdk)
    add_subdirectory(../sdk ai_chat_sdk)
endif()

add_executable(chat_server main.cpp chat_server.cpp)
target_link_libraries(chat_server PRIVATE ai_chat_sdk gflags)

# 让程序在构建目录也能找到网页和默认配置。
foreach(asset index.html style.css app.js)
    configure_file(www/${asset} www/${asset} COPYONLY)
endforeach()
configure_file(chat_server.conf chat_server.conf COPYONLY)
