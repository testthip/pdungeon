cmake_minimum_required(VERSION 3.21)
project(DarkEyes VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()
qt_add_executable(DarkEyes src/main.cpp)
target_link_libraries(DarkEyes PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
set_target_properties(DarkEyes PROPERTIES
    QT_ANDROID_PACKAGE_NAME "com.testthip.darkeyes"
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE 1)
