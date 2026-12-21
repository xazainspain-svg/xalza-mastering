cmake_minimum_required(VERSION 3.22)
project(XazaDSPCore VERSION 1.1.0 LANGUAGES CXX)

# Header-only library: other projects use   add_subdirectory(<lab>/00_CORE)  +  target_link_libraries(x PRIVATE xazadsp::core)
add_library(xazadsp_core INTERFACE)
add_library(xazadsp::core ALIAS xazadsp_core)
target_include_directories(xazadsp_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(xazadsp_core INTERFACE cxx_std_20)

option(XAZADSP_BUILD_TESTS "Build XazaDSP Core unit tests (Catch2)" ${PROJECT_IS_TOP_LEVEL})
if(XAZADSP_BUILD_TESTS)
    include(FetchContent)
    if(NOT TARGET Catch2::Catch2WithMain)
        FetchContent_Declare(Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG v3.7.1
            GIT_SHALLOW ON)
        FetchContent_MakeAvailable(Catch2)
    endif()
    add_executable(xazadsp_core_tests tests/CoreTests.cpp)
    target_link_libraries(xazadsp_core_tests PRIVATE xazadsp::core Catch2::Catch2WithMain)
    if(MSVC)
        target_compile_options(xazadsp_core_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(xazadsp_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    include(CTest)
    add_test(NAME xazadsp_core_tests COMMAND xazadsp_core_tests)
endif()
