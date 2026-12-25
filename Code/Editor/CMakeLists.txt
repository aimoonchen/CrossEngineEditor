#
# Copyright (c) Cross-Engine Editor Project.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

if(NOT CEE_EDITOR_TARGET)
    include("${CEE_ROOT}/cmake/BackendSdks.cmake")
    set(CEE_EDITOR_TARGET CrossEngineEditor)
    add_executable(CrossEngineEditor WIN32 Source/main.cpp)
    cee_deploy(CrossEngineEditor)
endif()
add_subdirectory("../../External" "${CMAKE_CURRENT_BINARY_DIR}/External")
cee_target(${CEE_EDITOR_TARGET})
cee_sources(${CEE_EDITOR_TARGET} crossengineeditor_files.cmake)
cee_qt(${CEE_EDITOR_TARGET})
target_include_directories(${CEE_EDITOR_TARGET} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(${CEE_EDITOR_TARGET} PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets
    AZ::AzCore AZ::AzFramework AZ::AzQtComponents AZ::AzToolsFramework
    ads::qtadvanceddocking)

set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Application/CrossEngineEditorApplication.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/AssetEditor/AssetEditorWindow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Window/EditorConsole.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Application/SceneHistory.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Application/CeeAssetBrowserService.cpp
    TARGET_DIRECTORY ${CEE_EDITOR_TARGET}
    PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)

if(NOT CEE_EDITOR_TARGET STREQUAL "CrossEngineEditor")
    return()
endif()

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

option(CEE_ENABLE_DOCUMENT_TESTS "Include the opt-in null backend document smoke test" OFF)
if(CEE_ENABLE_DOCUMENT_TESTS)
    add_subdirectory(Tests)
    target_sources(CrossEngineEditor PRIVATE Tests/CeeDocumentTests.cpp Tests/SandboxFixtures.qrc)
    set_property(SOURCE Source/Application/RunEditor.cpp Source/Backends/LubanBackend.cpp APPEND PROPERTY COMPILE_DEFINITIONS CEE_ENABLE_DOCUMENT_TESTS)
    set_source_files_properties(Tests/CeeDocumentTests.cpp PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
endif()
