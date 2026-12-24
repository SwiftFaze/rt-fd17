cmake_minimum_required(VERSION 3.22)
project(RtFd17 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link the C++ runtime statically so the plugin loads on machines without it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The note generator. Plain C++, no JUCE, so it can be tested on its own.
add_library(fd17_dsp STATIC
    src/dsp/Engine.cpp
    src/dsp/History.cpp
    src/dsp/Roll.cpp)
target_include_directories(fd17_dsp PUBLIC src)
if(MSVC)
    target_compile_options(fd17_dsp PRIVATE /W4 /permissive- /fp:fast)
endif()

enable_testing()
add_executable(fd17_tests tests/EngineTests.cpp)
target_link_libraries(fd17_tests PRIVATE fd17_dsp)
add_test(NAME engine COMMAND fd17_tests)
add_executable(fd17_roll_tests tests/RollTests.cpp)
target_link_libraries(fd17_roll_tests PRIVATE fd17_dsp)
foreach(part RANGE 3) # they take a while, so ctest -j can run them side by side
    add_test(NAME rolls${part} COMMAND fd17_roll_tests part ${part} 4)
endforeach()
add_test(NAME rolls_timed COMMAND fd17_roll_tests timed)
set_tests_properties(rolls_timed PROPERTIES RUN_SERIAL TRUE)
add_executable(fd17_history_tests tests/HistoryTests.cpp)
target_link_libraries(fd17_history_tests PRIVATE fd17_dsp)
add_test(NAME history COMMAND fd17_history_tests)

option(FD17_PLUGIN "Build the plugin as well as the engine" ON)
if(FD17_PLUGIN)
    add_subdirectory(src/plugin)
endif()
