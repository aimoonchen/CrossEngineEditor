# SPDX-License-Identifier: Apache-2.0 OR MIT
# Change logical screen widths between processes, without changing the OS.
string(RANDOM LENGTH 12 id)
set(SHARED_USER_ROOT "${CMAKE_CURRENT_BINARY_DIR}/scale-${id}")
set(STAGE A2)
foreach(pass IN ITEMS first restart)
    set(ENV{CEE_VISUAL_CASE} "${pass}")
    if(pass STREQUAL first)
        set(ENV{QT_SCREEN_SCALE_FACTORS} "1;2")
    else()
        set(ENV{QT_SCREEN_SCALE_FACTORS} "2;1")
    endif()
    include("${CMAKE_CURRENT_LIST_DIR}/RunDocuments.cmake")
    file(COPY_FILE "${log}" "${SHARED_USER_ROOT}/${pass}.log")
    if(pass STREQUAL restart AND (NOT output MATCHES "Recovering session on " OR
        output MATCHES "Rejected layout|Refusing to save|Could not restore"))
        message(FATAL_ERROR "DPI change lost the saved layout in ${SHARED_USER_ROOT}")
    endif()
endforeach()
