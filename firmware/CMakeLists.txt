# ESP-IDF project for the photo frame. See README.md for the version.
cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Build only the parts of ESP-IDF that main/ asks for.
idf_build_set_property(MINIMAL_BUILD ON)
set(PROJECT_VER "0.9.1")
project(photoframe)
