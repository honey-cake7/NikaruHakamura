cmake_minimum_required(VERSION 3.20)
project(NikaruHakamura LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enable aggressive compiler optimizations for Release builds
if(MSVC)
    add_compile_options(/O2 /Oi /Ot /GL)
    add_link_options(/LTCG)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    add_compile_options("$<$<CONFIG:Release>:-O3;-march=native;-flto>")
    add_link_options("$<$<CONFIG:Release>:-flto>")
endif()

include_directories(include)

# Optional executable (once main.cpp is created)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
    file(GLOB_RECURSE ENGINE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
    add_executable(nikaru ${ENGINE_SOURCES})
endif()

enable_testing()
