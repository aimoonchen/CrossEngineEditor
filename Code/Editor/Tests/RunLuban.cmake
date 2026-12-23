# SPDX-License-Identifier: Apache-2.0 OR MIT
# Generate a disposable product. Reopen it with a second editor process, never a live project.
cmake_path(NATIVE_PATH BIN NORMALIZE bin_native)
set(ENV{PATH} "${bin_native};$ENV{PATH}")
string(RANDOM LENGTH 12 id)
set(work "${CMAKE_CURRENT_BINARY_DIR}/Luban project ${id}")
file(MAKE_DIRECTORY "${work}")
if(REPARENT AND REPARENT_FIXTURE)
    file(COPY "${REPARENT_FIXTURE}/scene.lbp" "${REPARENT_FIXTURE}/nodes.txt" DESTINATION "${work}")
    execute_process(COMMAND "${FIXTURE}" --verify "${work}/scene.lbp" "${work}/nodes.txt"
        WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
else()
    execute_process(COMMAND "${FIXTURE}" --generate "${work}/scene.lbp" "${work}/nodes.txt"
        WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
endif()
set(ENV{QT_FORCE_STDERR_LOGGING} 1)
set(ENV{CEE_TEST_OUTPUT} "${work}")
set(args "--engine=luban \"--project=${work}\" --scene=scene.lbp")
set(stages Luban LubanRead)
set(frames "[1-9][0-9]*")
if(REPARENT)
    set(stages Reparent)
elseif(CLIPBOARD)
    set(ENV{CEE_TEST_PRIVATE_CLIPBOARD} 1)
    set(stages Clipboard)
    set(frames "[0-9]+") # Noninteractive station, no swap chain.
endif()
foreach(stage IN LISTS stages)
    if(stage STREQUAL "LubanRead" AND "$ENV{CEE_MIXED_DPI}" STREQUAL "1")
        set(ENV{CEE_USER_ROOT} "${work}/user-Luban")
    else()
        set(ENV{CEE_USER_ROOT} "${work}/user-${stage}")
    endif()
    set(ENV{CEE_SANDBOX_STAGE} "${stage}")
    set(log "${CMAKE_CURRENT_BINARY_DIR}/sandbox_${stage}.log")
    execute_process(COMMAND "${PROBE}" "${bin_native}" "${args}" "${log}" "CEE Sandbox ${stage} finished" luban "${work}"
        RESULT_VARIABLE result)
    if(CLIPBOARD AND result EQUAL 77)
        if("$ENV{CEE_REQUIRE_CLIPBOARD}" STREQUAL "1")
            message(FATAL_ERROR "Cannot verify Windows clipboard access on a safe noninteractive station")
        endif()
        message(STATUS "SKIP: exclusive Windows clipboard unavailable")
        return()
    endif()
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Editor probe failed (${result}) in ${work}. See ${log}")
    endif()
    file(READ "${log}" output)
    if(NOT output MATCHES "CEE Sandbox ${stage} passed"
            OR NOT output MATCHES "CEE session luban starts=1 stops=1 frames=${frames} violations=0"
            OR output MATCHES "Trace::Assert|Trace::Error|CEE session violation|Sandbox failure")
        message(FATAL_ERROR "Luban editor failed (${result}) in ${work}. See ${log}\n${output}")
    endif()
endforeach()

if(CLIPBOARD)
    return()
endif()

if(REPARENT)
    file(READ "${work}/nodes.txt" nodes)
    string(REPLACE "\"Node\"" "\"Manual\"" expected "${nodes}")
    file(WRITE "${work}/expected.txt" "${expected}")
    execute_process(COMMAND "${FIXTURE}" --verify "${work}/scene.lbp" "${work}/expected.txt"
        WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
    return()
endif()

# Verify in a fresh native runtime without Qt, editor mirrors or the save path.
file(STRINGS "${work}/nodes.txt" nodes)
list(GET nodes 1 source)
string(REGEX MATCH "^[0-9]+" source "${source}")
foreach(key IN ITEMS parent child)
    file(STRINGS "${work}/keys.ini" value REGEX "^${key}=[0-9]+$")
    if(NOT value)
        message(FATAL_ERROR "Missing ${key} key in ${work}")
    endif()
    string(REGEX REPLACE "^${key}=" "" ${key} "${value}")
endforeach()
# Editor translation (3,-4,5) maps to native Luban (3,5,4).
file(APPEND "${work}/nodes.txt"
    "${parent} ${source} 0 0 0 0 0 0 0 1 1 \"Node\"\n"
    "${child} ${parent} 1 3 5 4 0 0 0 1 1 \"CEE child\"\n")
file(SHA256 "${work}/scene.lbp" before)
execute_process(COMMAND "${FIXTURE}" --verify "${work}/scene.lbp" "${work}/nodes.txt"
    WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${work}/scene.lbp" after)
if(NOT after STREQUAL before)
    message(FATAL_ERROR "Read-only verification changed the scene in ${work}")
endif()

file(GLOB_RECURSE copies "${work}/user-Luban/Recovery/*.lbp")
list(LENGTH copies count)
if(NOT count EQUAL 1)
    message(FATAL_ERROR "Expected one Luban recovery product in ${work}, found ${count}")
endif()
execute_process(COMMAND "${FIXTURE}" --verify "${copies}" "${work}/nodes.txt"
    WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
