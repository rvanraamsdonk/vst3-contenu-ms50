cmake_minimum_required(VERSION 3.23)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(MS50 VERSION 0.3.5 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)   # the Contenu kit (contenu/ui) uses C++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(MS50_BUILD_PLUGIN "Build the JUCE plugin (OFF: core, tools and tests only)" ON)
option(MS50_BUILD_SNAPSHOT "Build the headless UI snapshot tool" OFF)
set(MS50_JUCE_PATH "" CACHE PATH "Use a local JUCE checkout instead of downloading")

execute_process(COMMAND git describe --always --dirty
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE MS50_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT MS50_COMMIT)
    set(MS50_COMMIT "unknown")
endif()

# --- core (no JUCE) --------------------------------------------------------------------
add_library(ms50_core STATIC core/Presets.cpp core/Presets.h core/Ms50Engine.h)
target_include_directories(ms50_core PUBLIC core)
set_target_properties(ms50_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(ms50_core PUBLIC /W4)
else()
    target_compile_options(ms50_core PUBLIC -Wall -Wextra)
endif()

add_executable(render tools/render.cpp)
target_link_libraries(render PRIVATE ms50_core)
add_executable(qa tools/qa.cpp)
target_link_libraries(qa PRIVATE ms50_core)

# --- tests -----------------------------------------------------------------------------
enable_testing()
add_executable(core_tests tests/core_tests.cpp)
target_link_libraries(core_tests PRIVATE ms50_core)
add_test(NAME core_tests COMMAND core_tests)
# Every factory program, a fixed phrase: level per 0.1 s against the stored reference, and the CPU budget.
# After an intended change: qa regress docs/reference/regression.csv write
add_test(NAME program_regression COMMAND qa regress "${CMAKE_CURRENT_SOURCE_DIR}/docs/reference/regression.csv")
add_test(NAME cpu_budget COMMAND qa bench 20)
add_test(NAME program_survey COMMAND qa survey)

if(MS50_BUILD_PLUGIN)
    include(cmake/Plugin.cmake)
endif()
