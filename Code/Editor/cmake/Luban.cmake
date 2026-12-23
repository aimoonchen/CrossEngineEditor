# SPDX-License-Identifier: Apache-2.0 OR MIT
# The private CEE module owns the engine import. No graphics or ECS SDK is used here.
cee_import_sdk(Luban scene-edit scene-io viewport)
cee_sdk_path("${CEE_LUBAN_SDK_PREFIX}" "${CEE_LUBAN_SDK_PREFIX}/include/luban/Api.h")
add_library(CeeLubanRuntime MODULE Source/Backends/LubanRuntime.cpp)
cee_target(CeeLubanRuntime)
set_target_properties(CeeLubanRuntime PROPERTIES UNITY_BUILD OFF CXX_STANDARD 23 FOLDER Backends)
target_include_directories(CeeLubanRuntime PRIVATE Source)
target_link_libraries(CeeLubanRuntime PRIVATE AZ::AzCore Luban::Engine)
luban_deploy_runtime(CeeLubanRuntime)
cee_backend(Luban Source/Backends/LubanRuntime.h)
add_dependencies(CrossEngineEditor CeeLubanRuntime)
