# Luban and rbfx both vendor Diligent. Keep their headers, static libraries and
# process globals in different link units. Only the Luban backend loads this DLL.
set(CEE_LUBAN_ROOT "$ENV{CEE_LUBAN_ROOT}" CACHE PATH "Luban source tree")
set(CEE_LUBAN_PREBUILT "${CEE_LUBAN_ROOT}/build/windows-ninja" CACHE PATH "Matching Luban Ninja Multi-Config build")
set(_luban_default OFF)
if(WIN32 AND MSVC AND EXISTS "${CEE_LUBAN_PREBUILT}/lib/RelWithDebInfo/luban_scene.lib"
    AND EXISTS "${CEE_LUBAN_ROOT}/engine/scene/include/luban/scene/Scene.h")
    set(_luban_default ON)
endif()
option(CEE_ENABLE_LUBAN "Build the in-process Luban scene adapter (Windows x64)" OFF)
if(NOT CEE_ENABLE_LUBAN)
    return()
endif()
if(NOT WIN32 OR NOT MSVC OR NOT _luban_default)
    message(FATAL_ERROR "Luban requires the Windows x64 SDK. Check CEE_LUBAN_ROOT and CEE_LUBAN_PREBUILT.")
endif()

add_library(CeeLubanRuntime MODULE
    Source/Backends/LubanRuntime.cpp
    Source/Viewport/DiligentSceneRenderer.cpp
    Source/Viewport/DiligentDebugRenderer.cpp)
set_target_properties(CeeLubanRuntime PROPERTIES UNITY_BUILD OFF CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
target_include_directories(CeeLubanRuntime PRIVATE Source)
set(CEE_LUBAN_DILIGENT_ROOT "${CEE_LUBAN_ROOT}/third_party/DiligentEngine/DiligentCore" CACHE PATH
    "DiligentCore headers matching the static libraries in CEE_LUBAN_PREBUILT")
set(_dc "${CEE_LUBAN_DILIGENT_ROOT}")
load_cache("${CEE_LUBAN_PREBUILT}" READ_WITH_PREFIX _sdk_
    CMAKE_HOME_DIRECTORY DILIGENT_CORE_SOURCE_DIR DILIGENT_NVAPI_LIB_PATH
    DILIGENT_NO_DIRECT3D11 DILIGENT_NO_DIRECT3D12 DILIGENT_NO_VULKAN DILIGENT_NO_OPENGL
    LUBAN_PROFILE LUBAN_PROFILE_MEMORY)
if(NOT CEE_LUBAN_ROOT STREQUAL _sdk_CMAKE_HOME_DIRECTORY OR NOT _dc STREQUAL _sdk_DILIGENT_CORE_SOURCE_DIR)
    message(FATAL_ERROR "Luban headers must come from the SDK build's source tree: ${_sdk_CMAKE_HOME_DIRECTORY} (DiligentCore: ${_sdk_DILIGENT_CORE_SOURCE_DIR}).")
endif()
if(_sdk_DILIGENT_NO_DIRECT3D12 OR _sdk_LUBAN_PROFILE OR _sdk_LUBAN_PROFILE_MEMORY
    OR NOT EXISTS "${_sdk_DILIGENT_NVAPI_LIB_PATH}")
    message(FATAL_ERROR "CEE requires Luban with D3D12, its NVAPI library and LUBAN_PROFILE=OFF.")
endif()

# The standalone format writer and the DLL need the same SDK ABI but separate
# component registries. Keep SDK dependencies off the editor's link line.
add_library(CeeLubanSdk INTERFACE)
target_include_directories(CeeLubanSdk SYSTEM INTERFACE
    "${CEE_LUBAN_ROOT}/third_party/entt/src"
    "${CEE_LUBAN_ROOT}/third_party/stdexec/include"
    "${_dc}" "${_dc}/Graphics/GraphicsEngine/interface" "${_dc}/Primitives/interface"
    "${_dc}/Common/interface" "${_dc}/Platforms/interface" "${_dc}/Platforms/Basic/interface"
    "${_dc}/Platforms/Win32/interface")
foreach(module IN ITEMS scene asset math core exec io platform)
    target_include_directories(CeeLubanSdk SYSTEM INTERFACE "${CEE_LUBAN_ROOT}/engine/${module}/include")
endforeach()
target_compile_definitions(CeeLubanSdk INTERFACE PLATFORM_WIN32=1 D3D12_SUPPORTED=1
    D3D11_SUPPORTED=$<NOT:$<BOOL:${_sdk_DILIGENT_NO_DIRECT3D11}>>
    VULKAN_SUPPORTED=$<NOT:$<BOOL:${_sdk_DILIGENT_NO_VULKAN}>>
    GL_SUPPORTED=$<NOT:$<BOOL:${_sdk_DILIGENT_NO_OPENGL}>> GLES_SUPPORTED=0 METAL_SUPPORTED=0 WEBGPU_SUPPORTED=0
    LUBAN_PROFILE=0 LUBAN_PROFILE_MEMORY=0 NOMINMAX _ENABLE_EXTENDED_ALIGNED_STORAGE
    "$<$<CONFIG:debug>:DILIGENT_DEBUG;DILIGENT_DEVELOPMENT>")
target_compile_definitions(CeeLubanRuntime PRIVATE WIN32 WIN64
    AZ_BUILD_CONFIGURATION_TYPE="$<CONFIG>" "$<$<CONFIG:profile>:AZ_PROFILE_BUILD;_PROFILE;AZ_ENABLE_TRACING;AZ_ENABLE_DEBUG_TOOLS>"
    "$<$<CONFIG:debug>:AZ_DEBUG_BUILD;AZ_ENABLE_TRACING;AZ_ENABLE_DEBUG_TOOLS>" "$<$<CONFIG:release>:AZ_RELEASE_BUILD>")
target_compile_options(CeeLubanSdk INTERFACE /Zc:__cplusplus /permissive- /utf-8 /EHsc /U_HAS_EXCEPTIONS /Zc:preprocessor /Zc:externConstexpr /external:W0 /bigobj)
target_link_libraries(CeeLubanRuntime PRIVATE AZ::AzCore CeeLubanSdk dxgi d3dcompiler Shlwapi "${_sdk_DILIGENT_NVAPI_LIB_PATH}")
target_link_libraries(CeeLubanSdk INTERFACE ws2_32 mswsock winmm setupapi cfgmgr32 version imm32 hid)
set(_luban_libdir "${CEE_LUBAN_PREBUILT}/lib/$<IF:$<CONFIG:debug>,Debug,RelWithDebInfo>")
foreach(lib IN ITEMS luban_scene luban_asset luban_math luban_core luban_exec luban_io luban_platform SDL3-static
    Diligent-Common Diligent-Win32Platform Diligent-BasicPlatform Diligent-Primitives xxhash)
    target_link_libraries(CeeLubanSdk INTERFACE "${_luban_libdir}/${lib}.lib")
endforeach()
foreach(lib IN ITEMS
    Diligent-GraphicsEngineD3D12-static Diligent-GraphicsEngineD3DBase Diligent-GraphicsEngineNextGenBase
    Diligent-GraphicsEngine Diligent-GraphicsAccessories Diligent-ShaderTools)
    target_link_libraries(CeeLubanRuntime PRIVATE "${_luban_libdir}/${lib}.lib")
endforeach()
add_dependencies(CrossEngineEditor CeeLubanRuntime)
target_sources(CrossEngineEditor PRIVATE Source/Backends/LubanBackend.cpp Source/Backends/LubanBackend.h)
set_source_files_properties(Source/Backends/LubanBackend.cpp PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
target_compile_definitions(CrossEngineEditor PRIVATE CEE_HAVE_LUBAN=1)
