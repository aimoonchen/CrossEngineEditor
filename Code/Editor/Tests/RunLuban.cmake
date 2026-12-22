# SPDX-License-Identifier: Apache-2.0 OR MIT
# Generate a disposable product. Reopen it with a second editor process, never a live project.
cmake_path(NATIVE_PATH BIN NORMALIZE bin_native)
set(ENV{PATH} "${bin_native};$ENV{PATH}")
string(RANDOM LENGTH 12 id)
set(work "${CMAKE_CURRENT_BINARY_DIR}/Luban project ${id}")
file(MAKE_DIRECTORY "${work}")
execute_process(COMMAND "${FIXTURE}" "${work}/scene.lbp"
    WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
set(ENV{QT_FORCE_STDERR_LOGGING} 1)
set(ENV{CEE_TEST_OUTPUT} "${work}")
set(args "--engine=luban \"--project=${work}\" --scene=scene.lbp")
foreach(stage IN ITEMS Luban LubanRead)
    set(ENV{CEE_USER_ROOT} "${work}/user-${stage}")
    set(ENV{CEE_SANDBOX_STAGE} "${stage}")
    set(log "${CMAKE_CURRENT_BINARY_DIR}/sandbox_${stage}.log")
    execute_process(COMMAND "${PROBE}" "${bin_native}" "${args}" "${log}" "CEE Sandbox ${stage} finished" luban "${work}"
        RESULT_VARIABLE result)
    file(READ "${log}" output)
    if(NOT result EQUAL 0 OR NOT output MATCHES "CEE Sandbox ${stage} passed"
            OR NOT output MATCHES "CEE session luban starts=1 stops=1 frames=[1-9][0-9]* violations=0"
            OR output MATCHES "Trace::Assert|Trace::Error|CEE session violation|Sandbox failure")
        message(FATAL_ERROR "Luban editor failed (${result}) in ${work}. See ${log}\n${output}")
    endif()
endforeach()
