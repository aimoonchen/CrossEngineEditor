cee_framework(AzCore SHARED AzCore/azcore_files.cmake AzCore/std/azstd_files.cmake
    Platform/Windows/platform_windows_files.cmake)
target_include_directories(AzCore PUBLIC Platform/Windows Platform/Common)
target_compile_definitions(AzCore PRIVATE AZCORE_EXPORTS)
target_link_libraries(AzCore PUBLIC 3rdParty::Lua 3rdParty::RapidJSON 3rdParty::RapidXML
    3rdParty::ZLIB 3rdParty::zstd 3rdParty::cityhash)
target_link_options(AzCore PRIVATE /IGNORE:4217)
set_source_files_properties(AzCore/Memory/OSAllocator.cpp AzCore/Memory/PoolAllocator.cpp
    AzCore/Memory/SystemAllocator.cpp PROPERTIES COMPILE_DEFINITIONS O3DE_STACK_CAPTURE_DEPTH=3)

# Load the deployed Registry once, without user overrides from ~/.o3de or startup.cfg.
set_source_files_properties(AzCore/Component/ComponentApplication.cpp PROPERTIES
    COMPILE_DEFINITIONS "ALLOW_SETTINGS_REGISTRY_DEVELOPMENT_OVERRIDES=0;O3DE_STARTUP_CFG_FILE_CHECK_OVERRIDE=0")
target_compile_definitions(AzCore PRIVATE CEE_STANDALONE)
