# SPDX-License-Identifier: Apache-2.0 OR MIT
# Change logical screen widths between processes, without changing the OS.
string(RANDOM LENGTH 12 id)
set(SHARED_USER_ROOT "${CMAKE_CURRENT_BINARY_DIR}/scale-${id}")
set(STAGE A2)
# Qt 6.11 only enables per-screen overrides if an enumerated screen
# receives a factor other than 1. On a single 200% display "1;2" thus
# starts at 200% and never exercises a transition. Compose explicit
# non-unit factors with the global scale and check the observed DPR.
set(ENV{QT_SCALE_FACTOR} "0.5")
foreach(pass IN ITEMS first restart)
    set(ENV{CEE_VISUAL_CASE} "${pass}")
    if(pass STREQUAL first)
        set(ENV{QT_SCREEN_SCALE_FACTORS} "2;4")
        set(expected 1)
    else()
        set(ENV{QT_SCREEN_SCALE_FACTORS} "4;2")
        set(expected 2)
    endif()
    include("${CMAKE_CURRENT_LIST_DIR}/RunDocuments.cmake")
    file(COPY_FILE "${log}" "${SHARED_USER_ROOT}/${pass}.log")
    if(NOT output MATCHES "Qt [0-9.]+, DPR ${expected}[.]00, settings ")
        message(FATAL_ERROR "Unexpected display scale during ${pass} in ${SHARED_USER_ROOT}")
    endif()
    if(pass STREQUAL restart AND (NOT output MATCHES "Recovering session on " OR
        output MATCHES "Rejected layout|Refusing to save|Could not restore"))
        message(FATAL_ERROR "DPI change lost the saved layout in ${SHARED_USER_ROOT}")
    endif()
endforeach()
