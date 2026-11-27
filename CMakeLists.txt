cmake_minimum_required(VERSION 3.16)

# Diagnostics reads this string. The seams live beside main/ (software.md).
set(PROJECT_VER "0.1.0")
set(EXTRA_COMPONENT_DIRS input ui bridge logic probe)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(portula)
