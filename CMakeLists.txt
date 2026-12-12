cmake_minimum_required(VERSION 3.16)
project(AIChat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(sdk)
add_subdirectory(server)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(test)
endif()
