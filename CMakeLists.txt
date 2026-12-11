cmake_minimum_required(VERSION 3.25)
project(JES LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Keep the established build/my-widget and sibling jes-ipc paths.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

include(GNUInstallDirs)
option(JES_BUILD_LOCKSCREEN "Build the standalone Wayland session lock" ON)
add_subdirectory(src)
