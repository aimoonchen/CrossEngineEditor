# SPDX-License-Identifier: Apache-2.0 OR MIT
# Compile CEE-owned material sources with the tools supplied by the selected SDK.
foreach(tool IN ITEMS matc resgen)
    if(NOT TARGET Filament::${tool})
        message(FATAL_ERROR "Filament SDK missing host tool Filament::${tool}")
    endif()
endforeach()
set(material_dir "${PROJECT_SOURCE_DIR}/Assets/Filament")
set(resource_dir "${CMAKE_CURRENT_BINARY_DIR}/filament_resources/$<CONFIG>")
set(materials)
foreach(name IN ITEMS cee_overlay cee_lit_opaque)
    set(output "${resource_dir}/${name}.filamat")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${resource_dir}"
        COMMAND Filament::matc -o "${output}" "${material_dir}/${name}.mat"
        DEPENDS Filament::matc "${material_dir}/${name}.mat" VERBATIM)
    list(APPEND materials "${output}")
endforeach()
add_custom_command(OUTPUT "${resource_dir}/cee_filamat.c" "${resource_dir}/cee_filamat.h"
    COMMAND Filament::resgen -qcx "${resource_dir}" -p cee_filamat ${materials}
    DEPENDS Filament::resgen ${materials} VERBATIM)
target_sources(CeeBackendFilament PRIVATE "${resource_dir}/cee_filamat.c" "${resource_dir}/cee_filamat.h")
target_include_directories(CeeBackendFilament PRIVATE "${resource_dir}")
