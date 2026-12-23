# 3.21 is the first CMake version with the "Visual Studio 17 2022" generator.
cmake_minimum_required(VERSION 3.21)

project(game-performance-tracker LANGUAGES CXX)

add_executable(game-performance-tracker src/main.cpp)

# Compile as C++20, never an older version. CXX_EXTENSIONS OFF doesn't turn off
# Microsoft's own language extensions in MSVC.
set_target_properties(game-performance-tracker PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# Show more warnings than the default. They don't fail the build.
target_compile_options(game-performance-tracker PRIVATE /W4)
