cmake_minimum_required(VERSION 3.16)

# Diagnostics reads this string. The seams live beside main/ (software.md).
set(PROJECT_VER "0.1.0")
set(EXTRA_COMPONENT_DIRS input ui bridge logic probe)

# The uncongest callback is posted and runs after this L2CAP call returns (P-0080).
# A failed post does not run that callback inline (P-0081).
# Editing either script reconfigures this file.
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/tools/patch_l2cap_uncong.pl"
    "${CMAKE_CURRENT_LIST_DIR}/tools/patch_a2dp_tx_queue.pl")

execute_process(
    COMMAND perl ${CMAKE_CURRENT_LIST_DIR}/tools/patch_l2cap_uncong.pl $ENV{IDF_PATH}
    RESULT_VARIABLE PORTULA_L2CAP_PATCH
)
if(NOT PORTULA_L2CAP_PATCH EQUAL 0)
    message(FATAL_ERROR "L2CAP uncongest patch failed")
endif()

# A full source queue still has to signal the stack (P-0078).
execute_process(
    COMMAND perl ${CMAKE_CURRENT_LIST_DIR}/tools/patch_a2dp_tx_queue.pl $ENV{IDF_PATH}
    RESULT_VARIABLE PORTULA_A2DP_PATCH
)
if(NOT PORTULA_A2DP_PATCH EQUAL 0)
    message(FATAL_ERROR "A2DP tx queue patch failed")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(portula)
