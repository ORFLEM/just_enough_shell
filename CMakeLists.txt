cmake_minimum_required(VERSION 3.25)
project(JES LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Put jes-daemon and jes-ipc next to each other in the build tree.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

include(GNUInstallDirs)
option(JES_BUILD_LOCKSCREEN "Build the standalone Wayland session lock" ON)
option(JES_BUNDLE_VW_SHADERC "Install the private VW shader compiler with JES" OFF)
add_subdirectory(src)
