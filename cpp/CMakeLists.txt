# 3.21 is the first CMake version with the "Visual Studio 17 2022" generator.
cmake_minimum_required(VERSION 3.21)

project(game-performance-tracker LANGUAGES CXX)

# Compile as C++20, never an older version. CXX_EXTENSIONS OFF doesn't turn off
# Microsoft's own language extensions in MSVC.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Show more warnings than the default. They don't fail the build.
add_compile_options(/W4)

add_executable(game-performance-tracker
    src/main.cpp
    src/game_list.cpp
    src/tracker.cpp
)

# Put a copy of the game list next to the program. This is a target of its own because
# it has to run on every build, even when no code changed. The build fails if it fails.
add_custom_target(copy-game-list
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:game-performance-tracker>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/games.txt
        $<TARGET_FILE_DIR:game-performance-tracker>/games.txt
    COMMENT "Copying games.txt next to the program"
    VERBATIM
)
add_dependencies(game-performance-tracker copy-game-list)

# The automated tests: a program that checks the game list code.
add_executable(game-list-tests
    tests/game_list_tests.cpp
    src/game_list.cpp
    src/tracker.cpp
)
target_include_directories(game-list-tests PRIVATE src)
