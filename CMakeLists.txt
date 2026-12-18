cmake_minimum_required(VERSION 3.20)
project(EvoSim LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # lets VS Code's IntelliSense see exact compiler flags

# Default to an optimised build: simulation speed matters.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(EVOSIM_BUILD_GUI "Build the raylib viewer (evosim)" ON)

# Strict warnings for our own code only (not for raylib).
function(evosim_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# evo_core: the simulation itself. No graphics dependency at all.
# ---------------------------------------------------------------------------
add_library(evo_core STATIC
    src/sim/Genome.cpp
    src/sim/World.cpp
    src/sim/Stats.cpp
)
target_include_directories(evo_core PUBLIC src)
evosim_warnings(evo_core)

# ---------------------------------------------------------------------------
# evolab: headless experiment runner that writes CSV.
# ---------------------------------------------------------------------------
find_package(Threads REQUIRED)  # evolab runs seeds in parallel with std::thread
add_executable(evolab src/lab/main.cpp)
target_link_libraries(evolab PRIVATE evo_core Threads::Threads)
evosim_warnings(evolab)

# ---------------------------------------------------------------------------
# evosim: the interactive viewer. CMake downloads and builds raylib for you
# the first time you configure (needs an internet connection once).
# ---------------------------------------------------------------------------
if(EVOSIM_BUILD_GUI)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(raylib)

    add_executable(evosim
        src/app/main.cpp
        src/app/Renderer.cpp
    )
    target_link_libraries(evosim PRIVATE evo_core raylib)
    evosim_warnings(evosim)
endif()
