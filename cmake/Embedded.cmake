# SPDX-License-Identifier: Apache-2.0 OR MIT
get_filename_component(CEE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(CMAKE_MAP_IMPORTED_CONFIG_RELWITHDEBINFO "Profile;RelWithDebInfo;Release;")
include("${CEE_ROOT}/cmake/Dependencies.cmake")
include("${CEE_ROOT}/cmake/EditorTargets.cmake")
add_subdirectory("${CEE_ROOT}/Code/Framework" CEE/Framework)

function(cee_add_editor target)
    set(CEE_EDITOR_TARGET "${target}")
    add_subdirectory("${CEE_ROOT}/Code/Editor" CEE/Editor)
    cee_deploy(${target})
endfunction()

function(cee_configure_backend target)
    cee_target(${target})
    set_target_properties(${target} PROPERTIES UNITY_BUILD OFF)
    target_include_directories(${target} PRIVATE "${CEE_ROOT}/Code/Editor/Source")
    target_link_libraries(${target} PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets
        AZ::AzCore AZ::AzFramework AZ::AzQtComponents AZ::AzToolsFramework)
endfunction()
