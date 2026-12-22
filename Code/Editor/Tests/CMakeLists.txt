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
add_test(NAME sandbox_scale_restart COMMAND "${CMAKE_COMMAND}"
    "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/RunScaleChange.cmake")
set_tests_properties(sandbox_scale_restart PROPERTIES TIMEOUT 100 LABELS sandbox RESOURCE_LOCK sandbox_A2_log)
set_tests_properties(sandbox_A2 PROPERTIES RESOURCE_LOCK sandbox_A2_log)

# Keep the direct API checks and exercise qwindows separately. Each variant
# gets its own logs and disposable projects even when CTest runs in parallel.
function(cee_windows_input_test stage script)
    set(name sandbox_windows_${stage})
    set(work "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    file(MAKE_DIRECTORY "${work}")
    add_test(NAME ${name} COMMAND "${CMAKE_COMMAND}"
        "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
        ${ARGN} -P "${CMAKE_CURRENT_SOURCE_DIR}/${script}.cmake")
    set_tests_properties(${name} PROPERTIES TIMEOUT 160 LABELS sandbox
        ENVIRONMENT "CEE_WINDOWS_INPUT=1" WORKING_DIRECTORY "${work}")
endfunction()
cee_windows_input_test(A5 RunDocuments "-DSTAGE=A5")
add_test(NAME invalid_paths COMMAND "${CMAKE_COMMAND}" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/InvalidPaths.cmake")
set_tests_properties(invalid_paths PROPERTIES TIMEOUT 80)

if(CEE_ENABLE_LUBAN)
    # Keep the fixture writer's component registry separate from the DLL under test.
    add_executable(LubanFormatTests LubanFormatTests.cpp)
    target_include_directories(LubanFormatTests PRIVATE ../Source)
    target_include_directories(LubanFormatTests SYSTEM PRIVATE "${CEE_LUBAN_ROOT}/third_party/entt/src")
    foreach(module IN ITEMS scene asset math core)
        target_include_directories(LubanFormatTests SYSTEM PRIVATE "${CEE_LUBAN_ROOT}/engine/${module}/include")
    endforeach()
    target_compile_definitions(LubanFormatTests PRIVATE NOMINMAX LUBAN_PROFILE=0 LUBAN_PROFILE_MEMORY=0 _ENABLE_EXTENDED_ALIGNED_STORAGE)
    target_compile_features(LubanFormatTests PRIVATE cxx_std_23)
    target_compile_options(LubanFormatTests PRIVATE /Zc:__cplusplus /permissive- /utf-8 /EHsc /U_HAS_EXCEPTIONS /Zc:preprocessor /bigobj)
    foreach(lib IN ITEMS luban_scene luban_asset luban_math luban_core xxhash)
        target_link_libraries(LubanFormatTests PRIVATE
            "${CEE_LUBAN_PREBUILT}/lib/$<IF:$<CONFIG:debug>,Debug,RelWithDebInfo>/${lib}.lib")
    endforeach()
    set_target_properties(LubanFormatTests PROPERTIES FOLDER Tests RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests/$<CONFIG>")
    add_dependencies(LubanFormatTests CeeLubanRuntime)
    add_dependencies(CrossEngineEditor LubanFormatTests)
    add_test(NAME luban_formats COMMAND "${CMAKE_COMMAND}" -E env
        --modify "PATH=path_list_prepend:$<TARGET_FILE_DIR:CeeLubanRuntime>" "$<TARGET_FILE:LubanFormatTests>")
    set_tests_properties(luban_formats PROPERTIES TIMEOUT 30 LABELS sandbox)

    add_executable(LubanRuntimeTests LubanRuntimeTests.cpp)
    target_include_directories(LubanRuntimeTests PRIVATE ../Source)
    target_compile_features(LubanRuntimeTests PRIVATE cxx_std_23)
    set_target_properties(LubanRuntimeTests PROPERTIES FOLDER Tests RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests/$<CONFIG>")
    add_dependencies(CrossEngineEditor LubanRuntimeTests)
    add_test(NAME sandbox_luban COMMAND "${CMAKE_COMMAND}"
        "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
        "-DFIXTURE=$<TARGET_FILE:LubanRuntimeTests>" -P "${CMAKE_CURRENT_SOURCE_DIR}/RunLuban.cmake")
    set_tests_properties(sandbox_luban PROPERTIES TIMEOUT 160 LABELS sandbox)
    cee_windows_input_test(luban RunLuban "-DFIXTURE=$<TARGET_FILE:LubanRuntimeTests>")
    add_test(NAME sandbox_clipboard COMMAND "${CMAKE_COMMAND}" -DCLIPBOARD=ON
        "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
        "-DFIXTURE=$<TARGET_FILE:LubanRuntimeTests>" -P "${CMAKE_CURRENT_SOURCE_DIR}/RunLuban.cmake")
    set_tests_properties(sandbox_clipboard PROPERTIES TIMEOUT 90 LABELS sandbox
        SKIP_REGULAR_EXPRESSION "SKIP: exclusive Windows clipboard unavailable")
endif()

if(CEE_ENABLE_GODOT)
    add_test(NAME sandbox_godot COMMAND "${CMAKE_COMMAND}"
        "-DPROBE=$<TARGET_FILE:CeeDesktopTests>" "-DBIN=$<TARGET_FILE_DIR:CrossEngineEditor>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/RunGodot.cmake")
    set_tests_properties(sandbox_godot PROPERTIES TIMEOUT 160 LABELS sandbox)
    cee_windows_input_test(godot RunGodot)
endif()
