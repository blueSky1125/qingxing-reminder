cmake_minimum_required(VERSION 3.21)
project(ReminderApp LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus)
    add_compile_definitions(NOMINMAX UNICODE _UNICODE)
    add_compile_definitions(SQLITE_ENABLE_FTS5)  # 全文搜索（v2 备用）
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets Network HttpServer Sql)

qt_standard_project_setup(REQUIRES 6.6)

# SQLite 单独编译为静态库，避免与 Qt 源码生成机制冲突
add_library(sqlite3 STATIC third_party/sqlite3/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party/sqlite3)
if(MSVC)
    target_compile_definitions(sqlite3 PRIVATE SQLITE_ENABLE_FTS5)
endif()

set(SOURCES
    src/main.cpp
    src/app/Application.cpp
    src/app/Application.h
    src/core/Database.cpp
    src/core/Database.h
    src/core/ReminderTask.h
    src/core/ReminderRepository.cpp
    src/core/ReminderRepository.h
    src/core/Scheduler.cpp
    src/core/Scheduler.h
    src/api/HttpServer.cpp
    src/api/HttpServer.h
    src/ui/ReminderPopup.cpp
    src/ui/ReminderPopup.h
    src/ui/AddReminderDialog.cpp
    src/ui/AddReminderDialog.h
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/ui/ReminderItemWidget.cpp
    src/ui/ReminderItemWidget.h
    src/ui/TrayIcon.cpp
    src/ui/TrayIcon.h
    src/platform/WindowsTopmost.cpp
    src/platform/WindowsTopmost.h
    src/platform/Win32TrayIcon.cpp
    src/platform/Win32TrayIcon.h
    src/platform/AppIcon.cpp
    src/platform/AppIcon.h
)

qt_add_executable(ReminderApp WIN32 ${SOURCES})

target_include_directories(ReminderApp PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(ReminderApp PRIVATE
    sqlite3
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::HttpServer
)

if(WIN32)
    target_link_libraries(ReminderApp PRIVATE user32)
endif()

set_target_properties(ReminderApp PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
