cee_framework(AzToolsFramework.Static STATIC AzToolsFramework/aztoolsframework_static_files.cmake)
cee_qt(AzToolsFramework.Static)
target_include_directories(AzToolsFramework.Static PUBLIC AzToolsFramework)
target_link_libraries(AzToolsFramework.Static PUBLIC AZ::AzCore AZ::AzQtComponents)

cee_framework(AzToolsFramework SHARED AzToolsFramework/aztoolsframework_files.cmake
    Platform/Windows/platform_windows_files.cmake)
cee_qt(AzToolsFramework)
target_include_directories(AzToolsFramework PUBLIC AzToolsFramework)
target_compile_definitions(AzToolsFramework PRIVATE AZTF_EXPORTS O3DE_PYTHON_SITE_PACKAGE_SUBPATH="Lib/site-packages"
    $<$<CONFIG:debug>:ENABLE_UNDOCACHE_CONSISTENCY_CHECKS>)
target_link_libraries(AzToolsFramework PRIVATE 3rdParty::SQLite AZ::AzCore Qt6::WidgetsPrivate
    PUBLIC Qt6::Widgets AZ::AzFramework AZ::AzFramework.NativeUI AZ::AzToolsFramework.Static AZ::AzQtComponents)
# SQLite's Windows archive requests LIBCMT. Use the same DLL CRT as the rest of the host.
target_link_options(AzToolsFramework PRIVATE /NODEFAULTLIB:LIBCMT)
