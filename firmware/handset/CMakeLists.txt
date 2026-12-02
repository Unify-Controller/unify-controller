cmake_minimum_required(VERSION 3.16)

# Components shared by every Unify device (protocol, input math, ...).
# APPEND, not set: PlatformIO passes its src/ folder in this same variable,
# and overwriting it would silently drop main.c from the build.
list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(unify_handset)
