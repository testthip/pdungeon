# PDungeon - Qt 6 build (Android / desktop). The Symbian N8 build uses PDungeon.pro instead.
cmake_minimum_required(VERSION 3.21)
project(PDungeon VERSION 0.7.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()

option(PD_TESTMODE "Test button on the skill screen (jump floors, god mode...)" ON)

file(GLOB PD_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)

qt_add_executable(PDungeon ${PD_SOURCES})

# Resources: same paths as pdungeon.qrc (:/assets/...), added per target so they are linked into the Android .so
file(GLOB_RECURSE PD_ASSETS RELATIVE ${CMAKE_SOURCE_DIR} CONFIGURE_DEPENDS assets/*.png assets/*.pcm)
qt_add_resources(PDungeon "pdungeon_assets" PREFIX "/" FILES ${PD_ASSETS})
target_include_directories(PDungeon PRIVATE src)
target_link_libraries(PDungeon PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
if(PD_TESTMODE)
    target_compile_definitions(PDungeon PRIVATE TESTMODE)
endif()
# Sound (PD_SOUND) is off for now: the old code uses Qt Mobility; QAudioSink port comes in M7d.

set_target_properties(PDungeon PROPERTIES
    QT_ANDROID_PACKAGE_NAME "com.testthip.pdungeon"
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE 1
)
