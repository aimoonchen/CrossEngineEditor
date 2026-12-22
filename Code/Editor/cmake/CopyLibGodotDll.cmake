# SPDX-License-Identifier: Apache-2.0 OR MIT
# Keep the search order aligned with kLibGodotNames in GodotBackend.cpp.
foreach(name IN ITEMS godot.windows.editor.dev.x86_64.dll godot.windows.editor.x86_64.dll
        libgodot.windows.editor.dev.x86_64.dll libgodot.windows.editor.x86_64.dll libgodot.dll)
    if(EXISTS "${CEE_GODOT_ROOT}/bin/${name}")
        file(COPY_FILE "${CEE_GODOT_ROOT}/bin/${name}" "${CEE_GODOT_DLL_DEST}/${name}" ONLY_IF_DIFFERENT)
        message(STATUS "Deployed ${name}")
        return()
    endif()
endforeach()
message(WARNING "No Godot runtime under ${CEE_GODOT_ROOT}/bin. The backend requires a matching DLL to start.")
