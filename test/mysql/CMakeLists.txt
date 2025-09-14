cmake_minimum_required(VERSION 3.10)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

project(mysql)

aux_source_directory(. SRC_LIST)

include_directories(${INCLUDE_PATH})
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test ${SRC_LIST})
target_link_libraries(test mgnetframe)
target_link_directories(test PUBLIC ../lib)