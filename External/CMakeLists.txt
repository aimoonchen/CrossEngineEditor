#
# Copyright (c) Cross-Engine Editor Project.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
# ADS is part of the editor. Engine SDKs are opt-in and may live outside this repository.
set(CEE_EXTERNAL_ROOT "${CMAKE_CURRENT_LIST_DIR}")
function(cee_add_ads)
    set(BUILD_STATIC ON)
    set(BUILD_EXAMPLES OFF)
    set(QT_VERSION_MAJOR 6)
    set(QT_DIR "${Qt6_DIR}")
    add_subdirectory(Qt-Advanced-Docking-System ads EXCLUDE_FROM_ALL)
    if(CMAKE_GENERATOR MATCHES "Visual Studio")
        target_compile_options(qtadvanceddocking-qt6 PRIVATE "/MP${CEE_MSVC_PARALLEL}")
    endif()
endfunction()
cee_add_ads()

# DiligentEngine (RHI) - optional, gated so the editor still builds without it.
# =======================================================================================
set(CEE_DILIGENT_ROOT "${CEE_EXTERNAL_ROOT}/DiligentEngine" CACHE PATH "DiligentEngine source directory")

option(CEE_ENABLE_DILIGENT "Build the DiligentEngine RHI backend for CrossEngineEditor" OFF)

# rbfx VENDORS its own full copy of DiligentEngine (Source/ThirdParty/Diligent) and always
# builds it as its renderer. Our standalone DiligentEngine source declares the SAME
# Diligent-* target names, which is a fatal duplicate-target collision. rbfx + Godot are the
# primary real-engine backends, so when rbfx is enabled we suppress our standalone Diligent
# source (the DiligentBackend is only a bring-up RHI and is superseded by rbfx here).
option(CEE_ENABLE_RBFX "Build the rbfx (Urho3D) engine backend for CrossEngineEditor" OFF)
if(CEE_ENABLE_RBFX AND CEE_ENABLE_DILIGENT)
    message(STATUS "CrossEngineEditor: rbfx enabled -> disabling standalone DiligentEngine source "
                   "(rbfx vendors its own Diligent; avoids duplicate Diligent-* targets).")
    set(CEE_ENABLE_DILIGENT OFF)
endif()

if(CEE_ENABLE_DILIGENT AND EXISTS ${CEE_DILIGENT_ROOT}/CMakeLists.txt)
    # Use local sources for the two upstream FetchContent dependencies when available.
    if(EXISTS "${PROJECT_SOURCE_DIR}/3rdParty/abseil-cpp/CMakeLists.txt" AND NOT DEFINED FETCHCONTENT_SOURCE_DIR_ABSEIL-CPP)
        set(FETCHCONTENT_SOURCE_DIR_ABSEIL-CPP "${PROJECT_SOURCE_DIR}/3rdParty/abseil-cpp" CACHE PATH "Abseil sources")
    endif()
    if(EXISTS "${PROJECT_SOURCE_DIR}/3rdParty/nvapi/nvapi.h" AND NOT DILIGENT_NVAPI_PATH)
        set(DILIGENT_NVAPI_PATH "${PROJECT_SOURCE_DIR}/3rdParty/nvapi" CACHE PATH "NVAPI sources" FORCE)
    endif()
    # The standalone demo uses only D3D12. Keep the vendor checkout minimal.
    set(DILIGENT_NO_DSR ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_DLSS ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_FSR ON CACHE BOOL "" FORCE)
    set(DILIGENT_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
    set(DILIGENT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(DILIGENT_BUILD_FX OFF CACHE BOOL "" FORCE)
    set(DILIGENT_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(DILIGENT_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
    set(DILIGENT_NO_OPENGL ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_VULKAN ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_DIRECT3D11 ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_METAL ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_WEBGPU ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_ARCHIVER ON CACHE BOOL "" FORCE)
    set(DILIGENT_INSTALL_CORE OFF CACHE BOOL "" FORCE)

    add_subdirectory("${CEE_DILIGENT_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/diligent" EXCLUDE_FROM_ALL)

    add_library(CrossEngine_Diligent INTERFACE)
    add_library(CrossEngine::Diligent ALIAS CrossEngine_Diligent)

    set(_cee_diligent_link "")
    foreach(_diligent_tgt
            Diligent-GraphicsEngineD3D12-static
            Diligent-Common
            Diligent-GraphicsAccessories
            Diligent-GraphicsTools
            Diligent-BuildSettings)
        if(TARGET ${_diligent_tgt})
            list(APPEND _cee_diligent_link ${_diligent_tgt})
            # Only real (non-INTERFACE) targets accept PRIVATE compile options. Some Diligent
            # targets (e.g. Diligent-BuildSettings) are INTERFACE libraries and must be skipped.
            get_target_property(_diligent_tgt_type ${_diligent_tgt} TYPE)
            if(MSVC AND NOT _diligent_tgt_type STREQUAL "INTERFACE_LIBRARY")
                target_compile_options(${_diligent_tgt} PRIVATE /WX-)
            endif()
        endif()
    endforeach()

    target_link_libraries(CrossEngine_Diligent INTERFACE ${_cee_diligent_link})
    target_include_directories(CrossEngine_Diligent INTERFACE
        ${CEE_DILIGENT_ROOT}/DiligentCore)
    target_compile_definitions(CrossEngine_Diligent INTERFACE CEE_HAVE_DILIGENT=1)


    set(CEE_HAVE_DILIGENT TRUE PARENT_SCOPE)
elseif(CEE_ENABLE_DILIGENT)
    message(FATAL_ERROR "Requested DILIGENT integration unavailable. Check CEE_DILIGENT_ROOT and its SDK. See cee_independent.md.")
endif()

# =======================================================================================
# rbfx (Urho3D fork) - optional real engine backend, gated so the editor still builds
# without it. Uses the local checkout via add_subdirectory (Plan §B1).
# =======================================================================================
# rbfx is large; building it is opt-in.
# Path to the rbfx source checkout. Override with -DCEE_RBFX_ROOT=<path> if needed.
set(CEE_RBFX_ROOT "$ENV{CEE_RBFX_ROOT}" CACHE PATH "Path to the rbfx (Urho3D) source checkout")

# A header snapshot under 3rdParty belongs to the parent CEE worktree.
# Asking git to search upwards would report the host revision as the SDK.
function(cee_describe_checkout root result)
    set(revision "")
    if(EXISTS "${root}/.git")
        execute_process(COMMAND git -C "${root}" describe --tags --always --dirty
            OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    endif()
    set(${result} "${revision}" PARENT_SCOPE)
endfunction()

if(CEE_ENABLE_RBFX AND EXISTS ${CEE_RBFX_ROOT}/CMakeLists.txt)
    # Build-log provenance: the checkout is a plain path (not a pinned source), so record
    # which revision this configure actually builds.
    cee_describe_checkout("${CEE_RBFX_ROOT}" _cee_rbfx_desc)
    if(_cee_rbfx_desc)
        message(STATUS "CrossEngineEditor: rbfx backend = ${_cee_rbfx_desc} (${CEE_RBFX_ROOT})")
    else()
        message(STATUS "CrossEngineEditor: rbfx backend at ${CEE_RBFX_ROOT} (not a git checkout - revision unknown)")
    endif()

    # rbfx build knobs: we only need the engine library, no samples/tools/tests.
    set(URHO3D_SAMPLES OFF CACHE BOOL "" FORCE)
    set(URHO3D_TOOLS OFF CACHE BOOL "" FORCE)
    set(URHO3D_PLAYER OFF CACHE BOOL "" FORCE)
    set(URHO3D_EDITOR OFF CACHE BOOL "" FORCE)
    set(URHO3D_EXTRAS OFF CACHE BOOL "" FORCE)
    set(URHO3D_PCH ON CACHE BOOL "" FORCE)
    # Leave the runtime's own editor, navigation and networking tools out of this host.
    set(URHO3D_NAVIGATION OFF CACHE BOOL "" FORCE)
    set(URHO3D_SYSTEMUI OFF CACHE BOOL "" FORCE)   # drops bundled ImGui/ImGuizmo
    set(URHO3D_RMLUI OFF CACHE BOOL "" FORCE)       # drops RmlUi (also uses ImGui)
    set(URHO3D_PROFILING OFF CACHE BOOL "" FORCE)   # drops tracy/TracyImGui
    set(URHO3D_NETWORK OFF CACHE BOOL "" FORCE)     # drops libdatachannel/OpenSSL alias
    set(URHO3D_TESTING OFF CACHE BOOL "" FORCE)
    # The editor presents through D3D12 only (matching the DiligentBackend bring-up). Disable the
    # Vulkan/OpenGL/D3D11 renderer backends so rbfx does not pull vulkan/vulkan.h, volk, GLEW, etc.
    # Keep the shader translator ON so the NO_* options are honoured (they are forced ON when the
    # translator is OFF, which would disable D3D12 too).
    set(URHO3D_SHADER_TRANSLATOR ON CACHE BOOL "" FORCE)
    set(URHO3D_GRAPHICS_NO_VULKAN ON CACHE BOOL "" FORCE)
    set(URHO3D_GRAPHICS_NO_GL ON CACHE BOOL "" FORCE)
    set(URHO3D_GRAPHICS_NO_D3D11 ON CACHE BOOL "" FORCE)
    set(URHO3D_GRAPHICS_NO_D3D12 OFF CACHE BOOL "" FORCE)

    # Embree sets /Ox in debug, which is incompatible with /RTC.
    string(REGEX REPLACE "/RTC[sum1]+( |$)" " " CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REGEX REPLACE "/RTC[sum1]+( |$)" " " CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    if(MSVC)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W0 /WX-")
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /W0 /WX-")
    endif()

    # Keep MSBuild paths short for the nested third-party projects.
    set(CEE_RBFX_BUILD_DIR "${CMAKE_BINARY_DIR}/rbfx" CACHE PATH "Short binary dir for rbfx subbuild")
    # rbfx's bundled Embree otherwise force-replaces the top-level profile configuration.
    set(DEFAULT_CMAKE_CONFIGURATION_TYPES_SET ON)
    add_subdirectory("${CEE_RBFX_ROOT}" "${CEE_RBFX_BUILD_DIR}" EXCLUDE_FROM_ALL)
    if(NOT TARGET Urho3D)
        message(FATAL_ERROR "rbfx present at ${CEE_RBFX_ROOT} but no 'Urho3D' target was created.")
    endif()

    if(MSVC)
        target_compile_options(Urho3D PRIVATE /WX-)
    endif()

    # Facade target the editor links against (single stable name), mirroring CrossEngine::Diligent.
    add_library(CrossEngine_Rbfx INTERFACE)
    add_library(CrossEngine::Rbfx ALIAS CrossEngine_Rbfx)
    target_link_libraries(CrossEngine_Rbfx INTERFACE Urho3D)
    # rbfx public headers are included as <Urho3D/...>, so expose the source root.
    target_include_directories(CrossEngine_Rbfx INTERFACE ${CEE_RBFX_ROOT}/Source)
    target_compile_definitions(CrossEngine_Rbfx INTERFACE CEE_HAVE_RBFX=1)


    set(CEE_HAVE_RBFX TRUE PARENT_SCOPE)
elseif(CEE_ENABLE_RBFX)
    message(FATAL_ERROR "Requested RBFX integration unavailable. Check CEE_RBFX_ROOT and its SDK. See cee_independent.md.")
endif()

# =======================================================================================
# Filament (PBR rendering engine) - optional real engine backend, PREBUILT consumption.
#
# Embedded alongside rbfx, Filament needs a separate build to avoid target name collisions.
# One-time bootstrap (MSVC, /MD):
#   cmake -E env --unset=MSYSTEM cmake -S I:/filament -B <prebuilt> -G "Visual Studio 18 2026" ^
#     -DUSE_STATIC_CRT=OFF -DFILAMENT_SKIP_SAMPLES=ON -DFILAMENT_SKIP_SDL2=ON ^
#     -DFILAMENT_SUPPORTS_VULKAN=OFF -DFILAMENT_ENABLE_MATDBG=OFF ^
#     -DFILAMENT_SHORTEN_MSVC_COMPILATION=OFF  (else Debug libs bake
#     _ITERATOR_DEBUG_LEVEL=0, root CMakeLists.txt:328, and MSVC refuses to link them
#     into the editor's IDL-2 binary: LNK2038)
#   cmake --build <prebuilt> --config Debug --target filament gltfio_core uberarchive stb ^
#     matc resgen filaflat filabridge math utils backend geometry image imageio ktxreader bluegl ^
#     basis_transcoder mikktspace
#   (then repeat --config RelWithDebInfo for the same targets: the editor's Profile/Release
#    links those; editor Debug links the Debug libs - see the CONFIG pair below)
# (--unset=MSYSTEM: Filament rejects MSYS2 environments on sight; Git Bash sets it.)
# =======================================================================================
option(CEE_ENABLE_FILAMENT "Build the Filament rendering engine backend for CrossEngineEditor" OFF)
set(CEE_FILAMENT_ROOT "$ENV{CEE_FILAMENT_ROOT}" CACHE PATH "Path to the Filament source checkout (headers)")
set(CEE_FILAMENT_PREBUILT "${PROJECT_SOURCE_DIR}/3rdParty/filament-standalone" CACHE PATH "Prebuilt standalone Filament build tree (see bootstrap above)")
# Editor Debug links filament Debug; editor Profile/Release link filament RelWithDebInfo
# (both release-CRT /MD, so no _ITERATOR_DEBUG_LEVEL clash). Bootstrap both configs once.
set(CEE_FILAMENT_CONFIG_DEBUG "Debug" CACHE STRING "Filament config paired with editor Debug")
set(CEE_FILAMENT_CONFIG_OPT "RelWithDebInfo" CACHE STRING "Filament config paired with editor Profile/Release")

if(CEE_ENABLE_FILAMENT AND EXISTS ${CEE_FILAMENT_ROOT}/filament/include/filament/Engine.h AND EXISTS ${CEE_FILAMENT_PREBUILT})
    # Build-log provenance (same pattern as rbfx).
    cee_describe_checkout("${CEE_FILAMENT_ROOT}" _cee_filament_desc)
    if(_cee_filament_desc)
        message(STATUS "CrossEngineEditor: filament backend = ${_cee_filament_desc} (${CEE_FILAMENT_ROOT}, prebuilt ${CEE_FILAMENT_PREBUILT} ${CEE_FILAMENT_CONFIG_OPT})")
    else()
        message(STATUS "CrossEngineEditor: filament backend at ${CEE_FILAMENT_ROOT} (prebuilt ${CEE_FILAMENT_PREBUILT})")
    endif()

    # Locate a prebuilt artifact (.lib / .exe) by name under the standalone tree. VS
    # multi-config default layout puts each target's output at a target-dir of varying
    # depth (filament/, libs/gltfio/, third_party/stb/tnt/...), so glob everything once
    # and filter by /<Config>/<name><ext>.
    file(GLOB_RECURSE _cee_filament_artifacts
        "${CEE_FILAMENT_PREBUILT}/*.lib" "${CEE_FILAMENT_PREBUILT}/*.exe")
    function(_cee_find_filament_artifact out name ext config)
        set(_cee_matches ${_cee_filament_artifacts})
        list(FILTER _cee_matches INCLUDE REGEX "/${config}/${name}${ext}$")
        list(SORT _cee_matches)
        if(_cee_matches)
            list(GET _cee_matches 0 _cee_first)
            set(${out} ${_cee_first} PARENT_SCOPE)
        else()
            set(${out} "" PARENT_SCOPE)
        endif()
    endfunction()

    # Static-lib closure needed by the editor backend (gltfio_core pulls ktxreader /
    # basis_transcoder / dracodec / meshoptimizer; geometry pulls mikktspace; filament
    # pulls backend+bluegl, filaflat, filabridge; uberarchive + stb for the ubershader
    # provider and image decoding). Resolved per config; generator expressions pick the
    # matching list for the editor config being linked.
    set(_cee_filament_lib_names filament backend bluegl math utils filaflat filabridge
        gltfio_core uberarchive stb ktxreader basis_transcoder mikktspace dracodec
        meshoptimizer webpdecoder uberzlib image imageio geometry astcenc smol fusion
        jpeg png zlib_static tinyexr)

    set(_cee_filament_debug_libs "")
    set(_cee_filament_opt_libs "")
    foreach(_cee_lib ${_cee_filament_lib_names})
        _cee_find_filament_artifact(_cee_dbg ${_cee_lib} ".lib" "${CEE_FILAMENT_CONFIG_DEBUG}")
        if(_cee_dbg)
            list(APPEND _cee_filament_debug_libs ${_cee_dbg})
        endif()
        _cee_find_filament_artifact(_cee_opt ${_cee_lib} ".lib" "${CEE_FILAMENT_CONFIG_OPT}")
        if(_cee_opt)
            list(APPEND _cee_filament_opt_libs ${_cee_opt})
        endif()
    endforeach()
    # Configure-time closure check: everything the editor links must exist, in BOTH paired
    # configs. A half-built Debug tree fails here instead of as LNK2019 at editor-Debug link
    # time; no Debug libs at all is legal for Profile/Release-only workflows (warn once).
    set(_cee_filament_required filament backend bluegl math utils filaflat filabridge
        gltfio_core uberarchive stb geometry image imageio ktxreader basis_transcoder
        mikktspace dracodec meshoptimizer)
    foreach(_cee_required ${_cee_filament_required})
        _cee_find_filament_artifact(_cee_path ${_cee_required} ".lib" "${CEE_FILAMENT_CONFIG_OPT}")
        if(NOT _cee_path)
            message(FATAL_ERROR
                "CrossEngineEditor: prebuilt Filament tree ${CEE_FILAMENT_PREBUILT} "
                "(${CEE_FILAMENT_CONFIG_OPT}) is missing: ${_cee_required}. "
                "Run the bootstrap build documented in External/CMakeLists.txt.")
        endif()
    endforeach()
    if(_cee_filament_debug_libs)
        foreach(_cee_required ${_cee_filament_required})
            _cee_find_filament_artifact(_cee_path ${_cee_required} ".lib" "${CEE_FILAMENT_CONFIG_DEBUG}")
            if(NOT _cee_path)
                message(FATAL_ERROR
                    "CrossEngineEditor: prebuilt Filament tree ${CEE_FILAMENT_PREBUILT} "
                    "(${CEE_FILAMENT_CONFIG_DEBUG}) is missing: ${_cee_required}. "
                    "Run the bootstrap build for both configs (External/CMakeLists.txt).")
            endif()
        endforeach()
    else()
        message(WARNING
            "CrossEngineEditor: no ${CEE_FILAMENT_CONFIG_DEBUG} filament libs found in "
            "${CEE_FILAMENT_PREBUILT}; editor Debug will not link (LNK2038 iterator-level "
            "mismatch). Build filament Debug (bootstrap above) or use Profile/Release.")
    endif()

    _cee_find_filament_artifact(CEE_MATC_EXE matc ".exe" "${CEE_FILAMENT_CONFIG_OPT}")
    _cee_find_filament_artifact(CEE_RESGEN_EXE resgen ".exe" "${CEE_FILAMENT_CONFIG_OPT}")
    if(NOT CEE_MATC_EXE OR NOT CEE_RESGEN_EXE)
        message(FATAL_ERROR
            "CrossEngineEditor: prebuilt Filament tree ${CEE_FILAMENT_PREBUILT} is missing "
            "the matc/resgen tools. Build them (see bootstrap in External/CMakeLists.txt).")
    endif()

    # Facade target - editor links this single name. Debug editor picks the filament Debug
    # libs, Profile/Release pick RelWithDebInfo (CRT/iterator ABI has to match).
    add_library(CrossEngine_Filament INTERFACE)
    add_library(CrossEngine::Filament ALIAS CrossEngine_Filament)
    if(WIN32)
        # The prebuilt WGL backend and utils::Path call these Windows APIs.
        target_link_libraries(CrossEngine_Filament INTERFACE opengl32 shlwapi)
    endif()
    if(_cee_filament_debug_libs)
        target_link_libraries(CrossEngine_Filament INTERFACE
            $<$<CONFIG:Debug>:${_cee_filament_debug_libs}>)
    endif()
    target_link_libraries(CrossEngine_Filament INTERFACE
        $<$<NOT:$<CONFIG:Debug>>:${_cee_filament_opt_libs}>)
    # Keep this include list in sync with the BEFORE PRIVATE copy in Code/Editor/CMakeLists.txt
    # (that copy exists to outrank rbfx's INTERFACE include order; both must name the same
    # filament roots).
    target_include_directories(CrossEngine_Filament INTERFACE
        ${CEE_FILAMENT_ROOT}/filament/include
        ${CEE_FILAMENT_ROOT}/filament/backend/include
        ${CEE_FILAMENT_ROOT}/libs/gltfio/include
        ${CEE_FILAMENT_ROOT}/libs/filabridge/include
        ${CEE_FILAMENT_ROOT}/libs/math/include
        ${CEE_FILAMENT_ROOT}/libs/utils/include
        ${CEE_FILAMENT_PREBUILT}/libs/gltfio   # generated materials/uberarchive.h
        ${CEE_FILAMENT_ROOT}/third_party/cgltf
        ${CEE_FILAMENT_ROOT}/third_party/robin-map/include
        ${CEE_FILAMENT_ROOT}/third_party/stb)
    target_compile_definitions(CrossEngine_Filament INTERFACE CEE_HAVE_FILAMENT=1)


    # --- CEE material pipeline: .mat -> matc -> .filamat -> resgen -> embedded blob -------
    # matc and the engine libs come from the same checkout + build, so the .filamat version
    # lock (M5) holds. resgen invocation mirrors filament's get_resgen_vars Windows branch:
    # -qcx <dir> -p <prefix> emits <dir>/<prefix>.c + <prefix>.h with
    # <PREFIX>_<STEM>_DATA/SIZE macros (root CMakeLists.txt:874-900).
    set(CEE_FILAMENT_ASSETS "${CMAKE_CURRENT_LIST_DIR}/../Assets/Filament")
    set(CEE_RESOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/filament_resources")
    file(MAKE_DIRECTORY "${CEE_RESOURCE_DIR}")

    set(CEE_FILAMAT_BINS "")
    foreach(_cee_mat cee_overlay cee_lit_opaque)
        set(_cee_filamat "${CEE_RESOURCE_DIR}/${_cee_mat}.filamat")
        add_custom_command(
            OUTPUT ${_cee_filamat}
            COMMAND ${CEE_MATC_EXE} -o ${_cee_filamat} ${CEE_FILAMENT_ASSETS}/${_cee_mat}.mat
            DEPENDS ${CEE_MATC_EXE} ${CEE_FILAMENT_ASSETS}/${_cee_mat}.mat
            COMMENT "CEE: compiling ${_cee_mat}.mat"
        )
        list(APPEND CEE_FILAMAT_BINS ${_cee_filamat})
    endforeach()

    set(CEE_RESGEN_HEADER "${CEE_RESOURCE_DIR}/cee_filamat.h")
    set(CEE_RESGEN_SOURCE "${CEE_RESOURCE_DIR}/cee_filamat.c")
    add_custom_command(
        OUTPUT ${CEE_RESGEN_HEADER} ${CEE_RESGEN_SOURCE} "${CEE_RESOURCE_DIR}/cee_filamat.bin"
        COMMAND ${CEE_RESGEN_EXE} -qcx ${CEE_RESOURCE_DIR} -p cee_filamat ${CEE_FILAMAT_BINS}
        DEPENDS ${CEE_RESGEN_EXE} ${CEE_FILAMAT_BINS}
        COMMENT "CEE: embedding Filament material blobs"
    )

    # dummy.c content is constant - write it at configure time (a `>` redirect inside
    # add_custom_command only works when the generator routes through a shell; Ninja does not).
    set(CEE_DUMMY_SRC "${CEE_RESOURCE_DIR}/dummy.c")
    file(CONFIGURE OUTPUT "${CEE_DUMMY_SRC}" CONTENT "//\n")

    add_library(cee_filamat_resources STATIC ${CEE_DUMMY_SRC} ${CEE_RESGEN_SOURCE})
    set_target_properties(cee_filamat_resources PROPERTIES FOLDER Libs/CrossEngine)
    if(MSVC)
        target_compile_options(cee_filamat_resources PRIVATE /WX-)
    endif()
    target_include_directories(cee_filamat_resources PUBLIC ${CEE_RESOURCE_DIR})

    target_link_libraries(CrossEngine_Filament INTERFACE cee_filamat_resources)

    set(CEE_HAVE_FILAMENT TRUE PARENT_SCOPE)
elseif(CEE_ENABLE_FILAMENT)
    message(FATAL_ERROR "Requested FILAMENT integration unavailable. Check CEE_FILAMENT_ROOT and its SDK. See cee_independent.md.")
endif()

# =======================================================================================
# Godot (libgodot) - optional real engine backend, gated so the editor still builds
# without it.
#
# Unlike rbfx/Diligent we do NOT add_subdirectory Godot: it is built out-of-tree with scons
# (scons platform=windows target=editor library_type=shared_library) into a libgodot DLL,
# and the editor loads that DLL at RUNTIME via LoadLibrary + libgodot_create_godot_instance
# (Plan §B1 / godot_migration.md §2). At BUILD time we only need Godot's GDExtension C-API headers so GodotBackend
# can call libgodot.h / gdextension_interface.h. This keeps Godot's enormous build graph out
# of our configure entirely and means enabling Godot never forces a multi-hour scons build.
# =======================================================================================
option(CEE_ENABLE_GODOT "Build the Godot (libgodot) engine backend for CrossEngineEditor" OFF)
set(CEE_GODOT_ROOT "$ENV{CEE_GODOT_ROOT}" CACHE PATH "Path to the Godot source checkout (for libgodot GDExtension headers)")

if(CEE_ENABLE_GODOT AND EXISTS ${CEE_GODOT_ROOT}/core/extension/libgodot.h)
    # Header-only INTERFACE facade: exposes Godot's include roots so GodotBackend can
    # #include "core/extension/libgodot.h" and the generated gdextension_interface header.
    # No link libraries: libgodot is resolved at runtime via LoadLibrary.
    add_library(CrossEngine_Godot INTERFACE)
    add_library(CrossEngine::Godot ALIAS CrossEngine_Godot)
    target_include_directories(CrossEngine_Godot INTERFACE
        ${CEE_GODOT_ROOT}
        ${CEE_GODOT_ROOT}/core/extension)
    target_compile_definitions(CrossEngine_Godot INTERFACE CEE_HAVE_GODOT=1)

    # Keep the external SDK read-only. Use the ABI headers that accompany the DLL.
    if(NOT EXISTS "${CEE_GODOT_ROOT}/core/extension/gdextension_interface.gen.h")
        message(FATAL_ERROR "Godot needs a matching scons build with gdextension_interface.gen.h.")
    endif()
    # The last git tag can be an earlier minor release. Read the checkout's version.py.
    foreach(part IN ITEMS major minor)
        file(STRINGS "${CEE_GODOT_ROOT}/version.py" version_line REGEX "^${part} *= *[0-9]+")
        if(NOT version_line MATCHES "= *([0-9]+)")
            message(FATAL_ERROR "Cannot determine Godot ${part} version from version.py")
        endif()
        set(godot_${part} "${CMAKE_MATCH_1}")
    endforeach()
    message(STATUS "Godot SDK: ${godot_major}.${godot_minor} (${CEE_GODOT_ROOT})")
    target_compile_definitions(CrossEngine_Godot INTERFACE
        CEE_GODOT_HEADER_VERSION_MAJOR=${godot_major} CEE_GODOT_HEADER_VERSION_MINOR=${godot_minor})
    set(CEE_HAVE_GODOT TRUE PARENT_SCOPE)
elseif(CEE_ENABLE_GODOT)
    message(FATAL_ERROR "Requested GODOT integration unavailable. Check CEE_GODOT_ROOT and its SDK. See cee_independent.md.")
endif()

# =======================================================================================
# Tracy profiler (client) - https://github.com/wolfpld/tracy  (source pinned to v0.14.1)
#
# Official standard integration (see tracy/manual, "Client markup"): compile the single
# TU public/TracyClient.cpp into a library, expose the public/ include dir, and define
# TRACY_ENABLE on everything that either builds that TU or #includes <tracy/Tracy.hpp>.
# Without TRACY_ENABLE every Tracy macro compiles to nothing, so the same instrumented
# source builds untouched when profiling is off.
#
# We build the client as a STATIC lib (no extra runtime DLL to deploy, matching ADS/
# Diligent), and gate it behind CEE_ENABLE_TRACY so a release build can drop it entirely.
# =======================================================================================
option(CEE_ENABLE_TRACY "Build the Tracy profiler client into CrossEngineEditor" OFF)
set(CEE_TRACY_ROOT ${CEE_EXTERNAL_ROOT}/tracy CACHE PATH "Path to the Tracy source checkout")

if(CEE_ENABLE_TRACY AND EXISTS ${CEE_TRACY_ROOT}/public/TracyClient.cpp)
    add_library(CrossEngine_TracyClient STATIC ${CEE_TRACY_ROOT}/public/TracyClient.cpp)

    # TRACY_ENABLE must be set both when compiling TracyClient.cpp and in every consumer TU that
    # includes <tracy/Tracy.hpp>, otherwise client and instrumentation disagree on whether the
    # zones exist (no-op mismatch). PUBLIC on the client TU + on the facade below covers both.
    target_compile_definitions(CrossEngine_TracyClient PUBLIC TRACY_ENABLE)
    target_include_directories(CrossEngine_TracyClient PUBLIC ${CEE_TRACY_ROOT}/public)

    # Call-stack sampling (Windows ETW) is the source of the multi-MB traces and the SymbolWorker /
    # DbgHelp symbol-resolution noise that polluted the §13 profiling. For reading our own
    # instrumentation zones/plots we do NOT want it: keep sampling OFF by default so a trace only
    # carries the ZoneScoped zones and TracyPlot values we explicitly emit. Flip CEE_TRACY_SAMPLING
    # ON (and run the editor as administrator) only when you specifically need the sampled call
    # stacks in the GUI's Statistics -> Sampling page.
    option(CEE_TRACY_SAMPLING "Enable Tracy call-stack / system-trace sampling (noisy, needs admin)" OFF)
    if(NOT CEE_TRACY_SAMPLING)
        # TRACY_NO_SAMPLING: disable per-thread call-stack sampling.
        # TRACY_NO_SYSTEM_TRACING: disable OS-level (ETW) context-switch / systrace capture.
        target_compile_definitions(CrossEngine_TracyClient PUBLIC TRACY_NO_SAMPLING TRACY_NO_SYSTEM_TRACING)
    endif()

    target_compile_features(CrossEngine_TracyClient PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(CrossEngine_TracyClient PRIVATE /W0 /WX-)
    else()
        target_compile_options(CrossEngine_TracyClient PRIVATE -w)
    endif()

    # Tracy's listen socket + symbol resolution need these Win32 libs.
    if(WIN32)
        target_link_libraries(CrossEngine_TracyClient PUBLIC ws2_32 dbghelp)
    endif()

    add_library(CrossEngine_Tracy INTERFACE)
    add_library(CrossEngine::Tracy ALIAS CrossEngine_Tracy)
    target_link_libraries(CrossEngine_Tracy INTERFACE CrossEngine_TracyClient)


    set(CEE_HAVE_TRACY TRUE PARENT_SCOPE)
elseif(CEE_ENABLE_TRACY)
    message(FATAL_ERROR "Requested TRACY integration unavailable. Check CEE_TRACY_ROOT and its SDK. See cee_independent.md.")
endif()
