#
# Copyright (c) Cross-Engine Editor Project.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

include("${PROJECT_SOURCE_DIR}/cmake/BackendSdks.cmake")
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

# Compile each adapter with its own SDK. A private static dependency propagates
# the final link requirements without exposing SDK includes or defines to the host.
function(cee_backend name)
    set(adapter CeeBackend${name})
    add_library(${adapter} STATIC
        Source/Backends/${name}Backend.h
        Source/Backends/${name}Backend.cpp
        ${ARGN})
    cee_target(${adapter})
    set_target_properties(${adapter} PROPERTIES CXX_STANDARD 23 UNITY_BUILD OFF FOLDER Backends)
    target_include_directories(${adapter} PRIVATE Source)
    target_link_libraries(${adapter} PRIVATE
        Qt6::Core Qt6::Gui Qt6::Widgets
        AZ::AzCore AZ::AzFramework AZ::AzQtComponents AZ::AzToolsFramework)
    if(CEE_HAVE_TRACY)
        target_link_libraries(${adapter} PRIVATE CrossEngine::Tracy)
        target_compile_definitions(${adapter} PRIVATE CEE_HAVE_TRACY=1)
        target_compile_options(${adapter} PRIVATE /wd4366 /wd4267 /wd4244 /wd4324 /wd4245)
    endif()
    target_link_libraries(CrossEngineEditor PRIVATE ${adapter})
    if(NOT name STREQUAL "Null")
        string(TOUPPER "${name}" key)
        target_compile_definitions(CrossEngineEditor PRIVATE CEE_HAVE_${key}=1)
    endif()
endfunction()

cee_backend(Null)
if(CEE_ENABLE_DILIGENT)
    cee_import_sdk(Diligent d3d12)
    cee_backend(Diligent
        Source/Viewport/DiligentSceneRenderer.h
        Source/Viewport/DiligentSceneRenderer.cpp
        Source/Viewport/DiligentDebugRenderer.h
        Source/Viewport/DiligentDebugRenderer.cpp)
    target_link_libraries(CeeBackendDiligent PRIVATE Diligent::Engine CeeBackendNull)
    diligent_deploy_runtime(CrossEngineEditor)
endif()

if(CEE_ENABLE_LUBAN)
    include(cmake/Luban.cmake)
endif()

if(CEE_ENABLE_RBFX)
    cee_import_sdk(Rbfx external-event-loop scene-edit)
    cee_backend(Rbfx Source/MaterialEditor/RbfxMaterialSource.h Source/MaterialEditor/RbfxMaterialSource.cpp)
    target_link_libraries(CeeBackendRbfx PRIVATE Rbfx::Engine)
    rbfx_deploy_runtime(CrossEngineEditor)
endif()

if(CEE_ENABLE_FILAMENT)
    cee_import_sdk(Filament scene-document material-tools)
    cee_sdk_path("${CEE_FILAMENT_SDK_PREFIX}" "${CEE_FILAMENT_SDK_PREFIX}/include/gltfio/SceneDocument.h")
    cee_backend(Filament Source/MaterialEditor/FilamentMaterialSource.h Source/MaterialEditor/FilamentMaterialSource.cpp)
    target_link_libraries(CeeBackendFilament PRIVATE Filament::Engine)
    include(cmake/FilamentMaterials.cmake)
    filament_deploy_runtime(CrossEngineEditor)
endif()

if(CEE_ENABLE_GODOT)
    cee_import_sdk(Godot gdextension libgodot)
    cee_sdk_path("${CEE_GODOT_SDK_PREFIX}" "${CEE_GODOT_SDK_PREFIX}/include/core/extension/gdextension_interface.gen.h")
    cee_backend(Godot Source/Backends/GodotApi.h
        Source/Backends/GodotMaterialSource.h Source/Backends/GodotMaterialSource.cpp)
    # libgodot is loaded explicitly. Expose only its public C API to this adapter.
    target_include_directories(CeeBackendGodot PRIVATE "${CEE_GODOT_SDK_PREFIX}/include")
    string(REPLACE "." ";" godot_version "${CEE_GODOT_SDK_VERSION}")
    list(GET godot_version 0 godot_major)
    list(GET godot_version 1 godot_minor)
    target_compile_definitions(CeeBackendGodot PRIVATE
        CEE_GODOT_HEADER_VERSION_MAJOR=${godot_major} CEE_GODOT_HEADER_VERSION_MINOR=${godot_minor})
    godot_deploy_runtime(CrossEngineEditor)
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
