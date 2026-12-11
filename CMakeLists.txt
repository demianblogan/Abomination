cmake_minimum_required(VERSION 3.31)

project(Abomination
    VERSION 0.5.0
    DESCRIPTION "A retro first-person shooter inspired by Quake (1996)"
    LANGUAGES C CXX  # C: the generated GLAD loader is written in C
)

if(NOT MSVC)
    message(FATAL_ERROR "Abomination supports only MSVC (Visual Studio) on Windows.")
endif()

# --- Language standard -------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # We do not use C++20 modules; skip the dependency scan

# --- Output folders ----------------------------------------------------------
# All executables (game, tests, later tools) go to one place: Build/<preset>/Binaries/<Config>/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Binaries)

# --- Project-wide helpers ----------------------------------------------------
include(CMake/CompilerOptions.cmake)

# Added to the version the game shows while the version is being made ("0.5.0-dev"). Emptied for the release, so the
# game shows "0.5.0"; the Release workflow refuses a tag while it is not empty.
set(ABOMINATION_VERSION_SUFFIX "-dev")

# --- Options -----------------------------------------------------------------
# Tracy zones in the code (see ThirdParty/Tracy). On for development builds; the Release workflow turns it off, so the
# package a player gets neither measures nor listens on a socket.
option(ABOMINATION_PROFILING "Build with the Tracy profiler client" ON)

# --- Targets -----------------------------------------------------------------
add_subdirectory(ThirdParty/EnTT)
add_subdirectory(ThirdParty/GLAD)
add_subdirectory(ThirdParty/Tracy)
add_subdirectory(SourceCode)

# --- Tests -------------------------------------------------------------------
enable_testing()
add_subdirectory(Tests)

# --- Packaging ---------------------------------------------------------------
include(CMake/Packaging.cmake)

# Make the game the default project to run in Visual Studio (F5).
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Abomination)
