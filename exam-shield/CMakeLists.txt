cmake_minimum_required(VERSION 3.15)
project(AIGlassesShield CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Visual Studio에서 한글 주석/문자열이 깨지지 않도록 UTF-8로 컴파일
if(MSVC)
    add_compile_options(/utf-8 /W3)
else()
    add_compile_options(-Wall -Wextra)
endif()

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_executable(shield ${SOURCES})
target_include_directories(shield PRIVATE include third_party/stb)
