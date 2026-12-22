#
# Copyright (c) Cross-Engine Editor Project.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

add_subdirectory("../../External" "${PROJECT_BINARY_DIR}/External")
add_executable(CrossEngineEditor WIN32)
cee_target(CrossEngineEditor)
cee_sources(CrossEngineEditor crossengineeditor_files.cmake)
cee_qt(CrossEngineEditor)
target_include_directories(CrossEngineEditor PRIVATE . Source)
target_link_libraries(CrossEngineEditor PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets
    AZ::AzCore AZ::AzFramework AZ::AzQtComponents AZ::AzToolsFramework
    ads::qtadvanceddocking)

# HARD CONSTRAINT (see Plan §A0): all first-party code compiles as C++23.
set_target_properties(CrossEngineEditor PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

if(CEE_HAVE_DILIGENT)
    target_link_libraries(CrossEngineEditor PRIVATE CrossEngine::Diligent)
    target_compile_definitions(CrossEngineEditor PRIVATE CEE_HAVE_DILIGENT=1)
    # The Diligent backend + debug renderer include Diligent headers, so they are only compiled
    # when the source/target is available. Kept out of unity builds because Diligent headers
    # define a lot of macros/enums that clash across translation units when merged.
    target_sources(CrossEngineEditor PRIVATE
        Source/Backends/DiligentBackend.h
        Source/Backends/DiligentBackend.cpp
        Source/Viewport/DiligentSceneRenderer.cpp
        Source/Viewport/DiligentDebugRenderer.h
        Source/Viewport/DiligentDebugRenderer.cpp
    )
    set_source_files_properties(
        Source/Backends/DiligentBackend.cpp
        Source/Viewport/DiligentSceneRenderer.cpp
        Source/Viewport/DiligentDebugRenderer.cpp
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON
    )
endif()

include(cmake/Luban.cmake)

if(CEE_HAVE_RBFX)
    target_link_libraries(CrossEngineEditor PRIVATE CrossEngine::Rbfx)
    target_compile_definitions(CrossEngineEditor PRIVATE CEE_HAVE_RBFX=1)
    # The rbfx backend includes Urho3D/EASTL headers, which define many macros/containers that
    # clash across translation units when merged, so keep it out of unity builds.
    target_sources(CrossEngineEditor PRIVATE
        Source/Backends/RbfxBackend.h
        Source/Backends/RbfxBackend.cpp
        Source/MaterialEditor/RbfxMaterialSource.h
        Source/MaterialEditor/RbfxMaterialSource.cpp
    )
    set_source_files_properties(
        Source/Backends/RbfxBackend.cpp
        Source/MaterialEditor/RbfxMaterialSource.cpp
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON
    )
    # rbfx public headers pull in rapidjson, which trips C5054 (operator '|' between different
    # enum types). An explicit warning promotion cannot
    # be undone by an in-header #pragma warning(disable) once the force-included VSCompat re-asserts
    # it per-TU. Demote it back to a (silenced) warning for the whole editor target instead.
    if(MSVC)
        target_compile_options(CrossEngineEditor PRIVATE /wd5054)
    endif()
endif()

if(CEE_HAVE_FILAMENT)
    target_link_libraries(CrossEngineEditor PRIVATE CrossEngine::Filament)
    target_compile_definitions(CrossEngineEditor PRIVATE CEE_HAVE_FILAMENT=1)
    # Filament's headers self-include as <math/...>, <utils/...>, <stb_image.h> - bare names
    # that rbfx's INTERFACE include paths ALSO satisfy (embree's math/, rbfx's vendored
    # stb), and rbfx is linked first so it wins the search order. Force Filament's roots to
    # the FRONT for this target so its headers (and the stb ABI its libs were built against)
    # resolve to the Filament checkout. Keep in sync with the facade list in
    # External/CMakeLists.txt (CrossEngine_Filament target_include_directories).
    target_include_directories(CrossEngineEditor BEFORE PRIVATE
        ${CEE_FILAMENT_ROOT}/filament/include
        ${CEE_FILAMENT_ROOT}/filament/backend/include
        ${CEE_FILAMENT_ROOT}/libs/gltfio/include
        ${CEE_FILAMENT_ROOT}/libs/filabridge/include
        ${CEE_FILAMENT_ROOT}/libs/math/include
        ${CEE_FILAMENT_ROOT}/libs/utils/include
        ${CEE_FILAMENT_PREBUILT}/libs/gltfio
        ${CEE_FILAMENT_ROOT}/third_party/cgltf
        ${CEE_FILAMENT_ROOT}/third_party/robin-map/include
        ${CEE_FILAMENT_ROOT}/third_party/stb)
    # Filament headers define many macros/enums that clash when merged into unity chunks.
    target_sources(CrossEngineEditor PRIVATE
        Source/Backends/FilamentBackend.h
        Source/Backends/FilamentBackend.cpp
        Source/MaterialEditor/FilamentMaterialSource.h
        Source/MaterialEditor/FilamentMaterialSource.cpp
    )
    set_source_files_properties(
        Source/Backends/FilamentBackend.cpp
        Source/MaterialEditor/FilamentMaterialSource.cpp
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON
    )
endif()

if(CEE_HAVE_GODOT)
    # Godot is embedded via the libgodot DLL loaded at RUNTIME (LoadLibrary), so there is no
    # build-time link dependency — only the header-only facade exposing Godot's include roots.
    target_link_libraries(CrossEngineEditor PRIVATE CrossEngine::Godot)
    target_compile_definitions(CrossEngineEditor PRIVATE CEE_HAVE_GODOT=1)
    # Keep out of unity builds: the Godot GDExtension headers define many macros/enums that
    # clash across translation units when merged (same rationale as rbfx/Diligent).
    target_sources(CrossEngineEditor PRIVATE
        Source/Backends/GodotApi.h
        Source/Backends/GodotBackend.h
        Source/Backends/GodotBackend.cpp
        Source/Backends/GodotMaterialSource.h
        Source/Backends/GodotMaterialSource.cpp
    )
    set_source_files_properties(
        Source/Backends/GodotBackend.cpp
        Source/Backends/GodotMaterialSource.cpp
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON
    )

    # Copy the runtime libgodot DLL next to the editor executable so `--backend godot` loads it
    # via LoadLibrary without needing it on PATH. Done at BUILD time (cmake -P script) so a DLL
    # produced by scons AFTER configure is still picked up — a configure-time file(GLOB) would
    # miss it. A warning is issued when no DLL exists yet so a header-only configure still builds.
    # Point at your build with -DCEE_GODOT_ROOT=<path>.
    add_custom_command(TARGET CrossEngineEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            "-DCEE_GODOT_ROOT=${CEE_GODOT_ROOT}"
            "-DCEE_GODOT_DLL_DEST=$<TARGET_FILE_DIR:CrossEngineEditor>"
            -P ${CMAKE_CURRENT_LIST_DIR}/cmake/CopyLibGodotDll.cmake
        COMMENT "Copying libgodot runtime DLL next to CrossEngineEditor")
endif()

# ---------------------------------------------------------------------------------------
# Tracy profiler client. Linked with plain target_link_libraries so its PUBLIC TRACY_ENABLE
# define + public/ include dir propagate to every CrossEngineEditor TU that #includes
# <tracy/Tracy.hpp> (via Source/Profiling/CrossEngineProfiler.h). CEE_HAVE_TRACY lets the
# profiler wrapper header no-op cleanly when the source is absent / disabled.
# ---------------------------------------------------------------------------------------
if(CEE_HAVE_TRACY)
    target_link_libraries(CrossEngineEditor PRIVATE CrossEngine::Tracy)
    target_compile_definitions(CrossEngineEditor PRIVATE CEE_HAVE_TRACY=1)
    # rbfx vendors its OWN (older) copy of Tracy under Source/ThirdParty/tracy/public and adds it
    # to our include path transitively. If <tracy/Tracy.hpp> resolves to THAT copy the client and
    # the instrumentation disagree on the config-mangled symbol names (GetProfiler_CFG_... vs the
    # plain GetProfiler), and the editor fails to link. Force OUR v0.14.1 public/ dir to the FRONT
    # of the search order (BEFORE) so <tracy/Tracy.hpp> always resolves to the same headers that
    # built TracyClient.cpp. Use CEE_TRACY_ROOT (not a relative path) so a -DCEE_TRACY_ROOT
    # override moves both the client TU and this include together.
    target_include_directories(CrossEngineEditor BEFORE PRIVATE
        ${CEE_TRACY_ROOT}/public)
    if(MSVC)
        target_compile_options(CrossEngineEditor PRIVATE /wd4366 /wd4267 /wd4244 /wd4324 /wd4245)
    endif()
endif()

set_source_files_properties(
    Source/Application/CrossEngineEditorApplication.cpp
    Source/AssetEditor/AssetEditorWindow.cpp
    Source/Window/EditorConsole.cpp
    Source/Application/SceneHistory.cpp
    Source/Application/CeeAssetBrowserService.cpp
    PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)

option(CEE_ENABLE_DOCUMENT_TESTS "Include the opt-in null backend document smoke test" OFF)
if(CEE_ENABLE_DOCUMENT_TESTS)
    add_subdirectory(Tests)
    target_sources(CrossEngineEditor PRIVATE Tests/CeeDocumentTests.cpp Tests/SandboxFixtures.qrc)
    set_property(SOURCE Source/main.cpp Source/Backends/LubanBackend.cpp APPEND PROPERTY COMPILE_DEFINITIONS CEE_ENABLE_DOCUMENT_TESTS)
    set_source_files_properties(Tests/CeeDocumentTests.cpp PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
endif()

add_custom_command(TARGET CrossEngineEditor POST_BUILD
    COMMAND "$<TARGET_FILE_DIR:Qt6::qmake>/windeployqt.exe"
        "$<IF:$<CONFIG:debug>,--debug,--release>" --no-translations --no-compiler-runtime
        --no-system-d3d-compiler --no-opengl-sw -svgwidgets -xml -opengl -openglwidgets "$<TARGET_FILE:CrossEngineEditor>"
    VERBATIM)

# Assets change independently of C++ compilation, so refresh them even on a no-op link.
add_custom_target(CeeEditorResources
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${PROJECT_SOURCE_DIR}/Assets/Editor"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Assets/Editor"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${PROJECT_SOURCE_DIR}/Assets/Engine"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Assets/Engine"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${PROJECT_SOURCE_DIR}/Registry"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Registry"
    VERBATIM)
add_dependencies(CrossEngineEditor CeeEditorResources)
