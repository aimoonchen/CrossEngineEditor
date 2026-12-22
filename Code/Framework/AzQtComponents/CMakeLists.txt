cee_framework(AzQtComponents SHARED AzQtComponents/azqtcomponents_files.cmake
    AzQtComponents/Platform/Windows/platform_windows_files.cmake)
cee_qt(AzQtComponents)
target_include_directories(AzQtComponents PUBLIC Platform/Windows PRIVATE AzQtComponents)
target_compile_definitions(AzQtComponents PRIVATE AZ_QT_COMPONENTS_EXPORT_SYMBOLS)
target_link_libraries(AzQtComponents PRIVATE AZ::AzFramework Qt6::WidgetsPrivate Magnification
    PUBLIC Qt6::Widgets Qt6::Svg Qt6::SvgWidgets Qt6::Xml AZ::AzCore)
