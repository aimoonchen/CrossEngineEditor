cee_framework(AzNetworking STATIC AzNetworking/aznetworking_files.cmake Platform/Windows/platform_windows_files.cmake)
target_include_directories(AzNetworking PUBLIC Platform/Common Platform/Windows)
target_link_libraries(AzNetworking PRIVATE AZ::AzCore 3rdParty::zstd 3rdParty::OpenSSL ws2_32
    PUBLIC 3rdParty::RapidJSON 3rdParty::RapidXML)

# Generate the packet API from the local XML and Jinja templates, never from a previous build.
set(generator "${PROJECT_SOURCE_DIR}/cmake/AzAutoGen.py")
set(gen "${CMAKE_CURRENT_BINARY_DIR}/Generated")
set(prefix "${gen}/AzNetworking/AutoGen/CorePackets.AutoPackets")
set(inputs "${CMAKE_CURRENT_BINARY_DIR}/packets.txt")
include(AzNetworking/aznetworking_files.cmake)
list(FILTER FILES INCLUDE REGEX "[.](xml|jinja)$")
list(TRANSFORM FILES PREPEND "AzNetworking/")
file(CONFIGURE OUTPUT "${inputs}" CONTENT "@FILES@" @ONLY)
set(rules "*.AutoPackets.xml,AutoPackets_Header.jinja,$path/$fileprefix.AutoPackets.h"
    "*.AutoPackets.xml,AutoPackets_Inline.jinja,$path/$fileprefix.AutoPackets.inl"
    "*.AutoPackets.xml,AutoPackets_Source.jinja,$path/$fileprefix.AutoPackets.cpp")
add_custom_command(OUTPUT "${prefix}.cpp" "${prefix}.h" "${prefix}.inl"
    COMMAND Python3::Interpreter "${generator}" AzNetworking "${CMAKE_CURRENT_BINARY_DIR}/TemplateCache/"
        "${gen}/" "${CMAKE_CURRENT_SOURCE_DIR}" "${inputs}" "${rules}"
    DEPENDS "${generator}" "${inputs}" ${FILES} VERBATIM)
target_sources(AzNetworking PRIVATE "${prefix}.cpp" "${prefix}.h" "${prefix}.inl")
target_include_directories(AzNetworking PUBLIC "${gen}")
