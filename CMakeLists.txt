cmake_minimum_required(VERSION 3.16)

if(DEFINED ENV{GEODE_SDK_DIR})
    set(GEODE_SDK_DIR "$ENV{GEODE_SDK_DIR}")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Geode")
    set(GEODE_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Geode")
else()
    set(GEODE_SDK_DIR "D:/GeodeSDK")
endif()

list(APPEND CMAKE_MODULE_PATH "${GEODE_SDK_DIR}/cmake")
include(GeodeMod)

project(FrameWindowCounter VERSION 1.0.0 LANGUAGES CXX)

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/engine.cpp
    src/bindings.cpp
    src/gui.cpp
    src/overlay.cpp
)

geode_mod(${PROJECT_NAME} SOURCES ${PROJECT_NAME})
