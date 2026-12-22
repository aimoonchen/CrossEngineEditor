# SPDX-License-Identifier: Apache-2.0 OR MIT
foreach(probe IN ITEMS EngineSessionTests CeeDesktopTests)
    add_executable(${probe} "${probe}.cpp")
    target_include_directories(${probe} PRIVATE ../Source)
    target_compile_features(${probe} PRIVATE cxx_std_23)
    set_target_properties(${probe} PROPERTIES FOLDER Tests RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests/$<CONFIG>")
    add_dependencies(CrossEngineEditor ${probe})
endforeach()
target_link_libraries(CeeDesktopTests PRIVATE user32)
add_test(NAME session COMMAND EngineSessionTests)
set_tests_properties(session PROPERTIES PASS_REGULAR_EXPRESSION "starts=1 stops=1 frames=2 violations=7")
add_test(NAME documents COMMAND "${CMAKE_COMMAND}"
    "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/RunDocuments.cmake")
set_tests_properties(documents PROPERTIES TIMEOUT 80)

# Opt in to the outstanding Sandbox contracts independently of the green suite.
# Move each stage into the default list once its assertions pass.
set(CEE_SANDBOX_PROBES "" CACHE STRING "Additional Sandbox tests to run (semicolon-separated stages A2..A6)")
set(stages A1 A2 A3 A4 A5 A6 ${CEE_SANDBOX_PROBES})
list(REMOVE_DUPLICATES stages)
foreach(stage IN LISTS stages)
    if(NOT stage MATCHES "^A[1-6]$")
        message(FATAL_ERROR "Unknown Sandbox test stage '${stage}'")
    endif()
    add_test(NAME sandbox_${stage} COMMAND "${CMAKE_COMMAND}"
        "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
        "-DSTAGE=${stage}" -P "${CMAKE_CURRENT_SOURCE_DIR}/RunDocuments.cmake")
    set_tests_properties(sandbox_${stage} PROPERTIES TIMEOUT 80 LABELS sandbox)
endforeach()
add_test(NAME sandbox_hotkeys COMMAND "${CMAKE_COMMAND}"
    "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/RunHotKeys.cmake")
set_tests_properties(sandbox_hotkeys PROPERTIES TIMEOUT 100 LABELS sandbox)
add_test(NAME sandbox_layout COMMAND "${CMAKE_COMMAND}"
    "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/RunLayouts.cmake")
set_tests_properties(sandbox_layout PROPERTIES TIMEOUT 180 LABELS sandbox)
add_test(NAME invalid_paths COMMAND "${CMAKE_COMMAND}" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/InvalidPaths.cmake")
set_tests_properties(invalid_paths PROPERTIES TIMEOUT 80)
