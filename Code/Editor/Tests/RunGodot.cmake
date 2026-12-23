# SPDX-License-Identifier: Apache-2.0 OR MIT
# Generate a disposable project. Reopen it with a second editor process, never a live project.
cmake_path(NATIVE_PATH BIN NORMALIZE bin_native)
set(ENV{PATH} "${bin_native};$ENV{PATH}")
string(RANDOM LENGTH 12 id)
set(work "${CMAKE_CURRENT_BINARY_DIR}/Godot project ${id}")
file(MAKE_DIRECTORY "${work}")
file(WRITE "${work}/project.godot" [=[config_version=5

[application]
config/name="CEE material test"
run/main_scene="res://root.tscn"

[rendering]
renderer/rendering_method="gl_compatibility"
]=])
# Godot derives user:// from config/name, independently of CEE_USER_ROOT.
# Keep parallel fixtures from rotating or opening one another's log.
file(APPEND "${work}/project.godot" "\n[debug]\nfile_logging/log_path=\"${work}/godot.log\"\n")
file(WRITE "${work}/root.tscn" [=[[gd_scene format=3]

[node name="Root" type="Node3D"]
]=])
set(ENV{QT_FORCE_STDERR_LOGGING} 1)
set(ENV{CEE_TEST_OUTPUT} "${work}")
set(args "--engine=godot \"--project=${work}\"")
foreach(stage IN ITEMS Godot GodotRead)
    set(ENV{CEE_USER_ROOT} "${CMAKE_CURRENT_BINARY_DIR}/user-${stage}-${id}")
    set(ENV{CEE_SANDBOX_STAGE} "${stage}")
    set(log "${CMAKE_CURRENT_BINARY_DIR}/sandbox_${stage}.log")
    execute_process(COMMAND "${PROBE}" "${bin_native}" "${args}" "${log}" "CEE Sandbox ${stage} finished" godot "${work}"
        RESULT_VARIABLE result)
    file(READ "${log}" output)
    if(NOT EXISTS "${work}/godot.log")
        message(FATAL_ERROR "Godot did not create the private project log in ${work}")
    endif()
    if(NOT result EQUAL 0 OR NOT output MATCHES "CEE Sandbox ${stage} passed"
            OR NOT output MATCHES "CEE session godot starts=1 stops=1 frames=[1-9][0-9]* violations=0"
            OR output MATCHES "Trace::Assert|Trace::Error|CEE session violation|Sandbox failure|ERROR:")
        message(FATAL_ERROR "Godot editor failed (${result}) in ${work}. See ${log}\n${output}")
    endif()
    file(SHA256 "${work}/standard.tres" current)
    if(stage STREQUAL "Godot")
        set(saved "${current}")
    elseif(NOT current STREQUAL saved)
        message(FATAL_ERROR "Reopening modified the saved material in ${work}")
    endif()
endforeach()
file(SHA256 "${work}/created.png" created)
file(SHA256 "${work}/reopen.png" reopened)
if(NOT created STREQUAL reopened)
    message(FATAL_ERROR "Godot preview changed after reopening in ${work}")
endif()
message(STATUS "Godot read-only reopen verified. Material ${saved}, preview ${created}")
