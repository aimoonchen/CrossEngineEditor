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
