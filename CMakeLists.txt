cmake_minimum_required(VERSION 3.25 FATAL_ERROR)

project(FrameWindowCounter VERSION 1.0.0 LANGUAGES CXX C)

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/engine.cpp
    src/bindings.cpp
    src/gui.cpp
    src/overlay.cpp
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_20)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK environment variable is not set. Run `geode sdk install` and restart your shell.")
endif()

file(TO_CMAKE_PATH "$ENV{GEODE_SDK}" GEODE_SDK_DIR)

add_subdirectory(${GEODE_SDK_DIR} ${CMAKE_BINARY_DIR}/geode-sdk)

setup_geode_mod(${PROJECT_NAME})
