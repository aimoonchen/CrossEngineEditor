cee_framework(AzFramework SHARED AzFramework/azframework_files.cmake Platform/Windows/platform_windows_files.cmake)
target_link_libraries(AzFramework PRIVATE AZ::AzCore PUBLIC AZ::AzNetworking 3rdParty::zstd 3rdParty::lz4)

cee_framework(AzFramework.NativeUI SHARED AzFramework/azframework_nativeui_files.cmake
    Platform/Windows/platform_nativeui_windows_files.cmake)
target_link_libraries(AzFramework.NativeUI PRIVATE AZ::AzCore AZ::AzFramework)
foreach(target IN ITEMS AzFramework AzFramework.NativeUI)
    target_compile_definitions(${target} PRIVATE AZF_EXPORTS)
    target_include_directories(${target} PUBLIC Platform/Windows PRIVATE Platform/Common)
endforeach()
