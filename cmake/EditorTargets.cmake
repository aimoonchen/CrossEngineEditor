# SPDX-License-Identifier: Apache-2.0 OR MIT
# Read the upstream file lists relative to their own directory.
function(cee_sources target)
    foreach(manifest IN LISTS ARGN)
        get_filename_component(base "${CMAKE_CURRENT_SOURCE_DIR}/${manifest}" DIRECTORY)
        unset(SKIP_UNITY_BUILD_INCLUSION_FILES)
        include("${CMAKE_CURRENT_SOURCE_DIR}/${manifest}")
        list(TRANSFORM FILES PREPEND "${base}/")
        target_sources(${target} PRIVATE ${FILES})
        if(SKIP_UNITY_BUILD_INCLUSION_FILES)
            list(TRANSFORM SKIP_UNITY_BUILD_INCLUSION_FILES PREPEND "${base}/")
            set_source_files_properties(${SKIP_UNITY_BUILD_INCLUSION_FILES} TARGET_DIRECTORY ${target} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
        endif()
    endforeach()
endfunction()

set(CEE_MSVC_PARALLEL 6 CACHE STRING "Maximum compiler workers per Visual Studio project")
function(cee_target target)
    set_target_properties(${target} PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 8)
    target_compile_definitions(${target} PRIVATE
        WIN32 WIN64 NOMINMAX _ENABLE_EXTENDED_ALIGNED_STORAGE _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING
        QT_DISABLE_DEPRECATED_UP_TO=0x060000 AZ_BUILD_CONFIGURATION_TYPE="$<IF:$<CONFIG:RelWithDebInfo>,profile,$<LOWER_CASE:$<CONFIG>>>"
        "$<$<CONFIG:debug>:_DEBUG;AZ_DEBUG_BUILD>"
        "$<$<CONFIG:profile,RelWithDebInfo>:_PROFILE;AZ_PROFILE_BUILD>"
        "$<$<CONFIG:release>:_RELEASE;AZ_RELEASE_BUILD>"
        "$<$<NOT:$<CONFIG:release>>:AZ_ENABLE_TRACING;AZ_ENABLE_DEBUG_TOOLS>")
    target_compile_options(${target} PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:/EHsc;/permissive-;/Zc:__cplusplus;/Zc:preprocessor;/bigobj;/utf-8;/external:W0;/wd4251;/wd4275;/wd4910;/FI${CEE_ROOT}/Code/Framework/AzCore/Platform/Common/VisualStudio/AzCore/Compat/VSCompat.h>")
    if(CMAKE_GENERATOR MATCHES "Visual Studio")
        target_compile_options(${target} PRIVATE "/MP${CEE_MSVC_PARALLEL}")
    endif()
endfunction()

function(cee_framework target type)
    add_library(${target} ${type})
    add_library(AZ::${target} ALIAS ${target})
    cee_target(${target})
    cee_sources(${target} ${ARGN})
    set_property(TARGET ${target} PROPERTY FOLDER Framework)
    target_include_directories(${target} PUBLIC .)
endfunction()

function(cee_qt target)
    get_target_property(sources ${target} SOURCES)
    set(paths "")
    foreach(file IN LISTS sources)
        if(file MATCHES "[.]ui$")
            get_filename_component(dir "${file}" DIRECTORY ABSOLUTE)
            list(APPEND paths "${dir}")
        endif()
    endforeach()
    list(REMOVE_DUPLICATES paths)
    set_target_properties(${target} PROPERTIES AUTOMOC ON AUTOMOC_PATH_PREFIX ON
        AUTOUIC ON AUTOUIC_SEARCH_PATHS "${paths}" AUTORCC ON)
endfunction()

function(cee_deploy target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "$<TARGET_FILE_DIR:Qt6::qmake>/windeployqt.exe"
            "$<IF:$<CONFIG:debug>,--debug,--release>" --no-translations --no-compiler-runtime
            --no-system-d3d-compiler --no-opengl-sw -svgwidgets -xml -opengl -openglwidgets "$<TARGET_FILE:${target}>"
        VERBATIM)

    # Assets change independently of C++ compilation, so refresh them even on a no-op link.
    add_custom_target(CeeEditorResources
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${CEE_ROOT}/Assets/Editor"
            "$<TARGET_FILE_DIR:${target}>/Assets/Editor"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${CEE_ROOT}/Assets/Engine"
            "$<TARGET_FILE_DIR:${target}>/Assets/Engine"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${CEE_ROOT}/Registry"
            "$<TARGET_FILE_DIR:${target}>/Registry"
        VERBATIM)
    add_dependencies(${target} CeeEditorResources)
endfunction()
