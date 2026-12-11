cmake_minimum_required(VERSION 3.16)
project(CoreRelayStarter LANGUAGES C CXX)

option(RELAY_BUILD_WINDOW "Build the raylib starter window" ON)
set(RELAY_RAYLIB_SOURCE_DIR "" CACHE PATH "Optional path to an unpacked raylib source tree")

add_library(relay_support STATIC src/relay_support.cpp)
target_include_directories(relay_support PUBLIC include)
target_compile_features(relay_support PUBLIC cxx_std_17)

# Member 1: simulation engine (no raylib dependency)
add_library(relay_engine STATIC src/engine.cpp src/maze.cpp src/generator.cpp)
target_link_libraries(relay_engine PUBLIC relay_support)

# Console checks for the engine
add_executable(engine_test tests/engine_test.cpp)
target_link_libraries(engine_test PRIVATE relay_engine)

add_executable(queue_test tests/queue_test.cpp)
target_link_libraries(queue_test PRIVATE relay_engine)

add_executable(tick_test tests/tick_test.cpp)
target_link_libraries(tick_test PRIVATE relay_engine)

add_executable(trace_missions tests/trace_missions.cpp)
target_link_libraries(trace_missions PRIVATE relay_engine)

add_executable(maze_test tests/maze_test.cpp)
target_link_libraries(maze_test PRIVATE relay_engine)

# Member 2: Task 6 generator checks
add_executable(generator_test tests/generator_test.cpp)
target_link_libraries(generator_test PRIVATE relay_engine)

# Task 10: console half of "compare two runs"
add_executable(compare_run tests/compare_run.cpp)
target_link_libraries(compare_run PRIVATE relay_engine)

if(RELAY_BUILD_WINDOW)
    if(RELAY_RAYLIB_SOURCE_DIR)
        set(BUILD_EXAMPLES OFF CACHE BOOL "Build raylib examples" FORCE)
        add_subdirectory("${RELAY_RAYLIB_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/raylib")
    else()
        find_package(raylib CONFIG REQUIRED)
    endif()
    add_executable(core_relay src/main.cpp)
    target_link_libraries(core_relay PRIVATE relay_engine raylib)

    # Raylib warm-up: 5 x 5 practice grid with Step, Run and Pause
    add_executable(warmup src/warmup.cpp)
    target_link_libraries(warmup PRIVATE raylib)
endif()
