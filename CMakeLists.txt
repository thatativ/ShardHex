cmake_minimum_required(VERSION 3.16)
project(ShardHex VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt5 COMPONENTS Widgets REQUIRED)

set(APP_SOURCES
    src/main.cpp
    src/hex_view_core.cpp
    src/hex_view_ui.cpp
    include/hex_view.hpp
)

if(WIN32)
    list(APPEND APP_SOURCES resources/app.rc)
endif()

add_executable(ShardHex WIN32 ${APP_SOURCES})
target_include_directories(ShardHex PRIVATE include)
target_link_libraries(ShardHex PRIVATE Qt5::Widgets)
