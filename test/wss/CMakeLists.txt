cmake_minimum_required(VERSION 3.10)
project(test)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(${INCLUDE_PATH})

set(WS_SERVER_PATH 
    ${CMAKE_CURRENT_SOURCE_DIR}/test-wss-server.cpp)

set(WS_CLIENT_PATH 
    ${CMAKE_CURRENT_SOURCE_DIR}/test-wss-client.cpp)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -fsanitize=address")
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(wssServer ${WS_SERVER_PATH})
target_link_directories(wssServer PUBLIC ../lib)
target_link_libraries(wssServer mgnetframe)

add_executable(wssClient ${WS_CLIENT_PATH})
target_link_directories(wssClient PUBLIC ../lib)
target_link_libraries(wssClient mgnetframe)