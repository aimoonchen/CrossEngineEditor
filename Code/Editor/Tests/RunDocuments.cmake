# SPDX-License-Identifier: Apache-2.0 OR MIT
cmake_path(NATIVE_PATH BIN NORMALIZE bin_native)
set(log "${CMAKE_CURRENT_BINARY_DIR}/documents.log")
set(ENV{CEE_RUN_DOCUMENT_TESTS} 1)
set(ENV{QT_FORCE_STDERR_LOGGING} 1)
execute_process(COMMAND "${PROBE}" "${bin_native}" "--engine=null" "${log}" "CEE document tests passed" null
    RESULT_VARIABLE result)
if(NOT EXISTS "${log}")
    message(FATAL_ERROR "No log from desktop test (${result})")
endif()
file(READ "${log}" output)
if(NOT result EQUAL 0 OR NOT output MATCHES "CEE session null starts=0 stops=0 frames=0 violations=0"
        OR output MATCHES "Trace::Assert|Trace::Error|CEE session violation|Document test failed|Could not initialize the editor root prefab")
    message(FATAL_ERROR "Isolated editor failed (${result}):\n${output}")
endif()
