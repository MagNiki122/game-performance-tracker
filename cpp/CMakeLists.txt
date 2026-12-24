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

# Everything except main.cpp, so that the program and its tests use the same code.
add_library(tracker-code STATIC
    src/clocks.cpp
    src/cpu_usage.cpp
    src/game_detection.cpp
    src/game_list.cpp
    src/ram_usage.cpp
    src/session.cpp
    src/text.cpp
    src/tracker.cpp
)
target_include_directories(tracker-code PUBLIC src)

add_executable(game-performance-tracker src/main.cpp)
target_link_libraries(game-performance-tracker PRIVATE tracker-code)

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

# The automated tests: one program that runs them all.
add_executable(tracker-tests
    tests/tests_main.cpp
    tests/cpu_usage_tests.cpp
    tests/game_detection_tests.cpp
    tests/game_list_tests.cpp
    tests/ram_usage_tests.cpp
)
target_link_libraries(tracker-tests PRIVATE tracker-code)
