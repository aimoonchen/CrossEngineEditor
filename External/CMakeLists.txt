#
# Copyright (c) Cross-Engine Editor Project.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
# ADS is part of the editor. Engine SDKs are opt-in and may live outside this repository.
set(CEE_EXTERNAL_ROOT "${CMAKE_CURRENT_LIST_DIR}")
function(cee_add_ads)
    set(BUILD_STATIC ON)
    set(BUILD_EXAMPLES OFF)
    set(QT_VERSION_MAJOR 6)
    set(QT_DIR "${Qt6_DIR}")
    add_subdirectory(Qt-Advanced-Docking-System ads EXCLUDE_FROM_ALL)
    if(CMAKE_GENERATOR MATCHES "Visual Studio")
        target_compile_options(qtadvanceddocking-qt6 PRIVATE "/MP${CEE_MSVC_PARALLEL}")
    endif()
endfunction()
cee_add_ads()

# Engine packages are resolved in Code/Editor, next to their private adapters.
# Only editor-owned dependencies are built here.

# Official standard integration (see tracy/manual, "Client markup"): compile the single
# TU public/TracyClient.cpp into a library, expose the public/ include dir, and define
# TRACY_ENABLE on everything that either builds that TU or #includes <tracy/Tracy.hpp>.
# Without TRACY_ENABLE every Tracy macro compiles to nothing, so the same instrumented
# source builds untouched when profiling is off.
#
# We build the client as a STATIC lib (no extra runtime DLL to deploy, matching ADS), and gate it behind CEE_ENABLE_TRACY so a release build can drop it entirely.
# =======================================================================================
option(CEE_ENABLE_TRACY "Build the Tracy profiler client into CrossEngineEditor" OFF)
set(CEE_TRACY_ROOT ${CEE_EXTERNAL_ROOT}/tracy CACHE PATH "Path to the Tracy source checkout")

if(CEE_ENABLE_TRACY AND EXISTS ${CEE_TRACY_ROOT}/public/TracyClient.cpp)
    add_library(CrossEngine_TracyClient STATIC ${CEE_TRACY_ROOT}/public/TracyClient.cpp)

    # TRACY_ENABLE must be set both when compiling TracyClient.cpp and in every consumer TU that
    # includes <tracy/Tracy.hpp>, otherwise client and instrumentation disagree on whether the
    # zones exist (no-op mismatch). PUBLIC on the client TU + on the facade below covers both.
    target_compile_definitions(CrossEngine_TracyClient PUBLIC TRACY_ENABLE)
    target_include_directories(CrossEngine_TracyClient PUBLIC ${CEE_TRACY_ROOT}/public)

    # Call-stack sampling (Windows ETW) is the source of the multi-MB traces and the SymbolWorker /
    # DbgHelp symbol-resolution noise that polluted the §13 profiling. For reading our own
    # instrumentation zones/plots we do NOT want it: keep sampling OFF by default so a trace only
    # carries the ZoneScoped zones and TracyPlot values we explicitly emit. Flip CEE_TRACY_SAMPLING
    # ON (and run the editor as administrator) only when you specifically need the sampled call
    # stacks in the GUI's Statistics -> Sampling page.
    option(CEE_TRACY_SAMPLING "Enable Tracy call-stack / system-trace sampling (noisy, needs admin)" OFF)
    if(NOT CEE_TRACY_SAMPLING)
        # TRACY_NO_SAMPLING: disable per-thread call-stack sampling.
        # TRACY_NO_SYSTEM_TRACING: disable OS-level (ETW) context-switch / systrace capture.
        target_compile_definitions(CrossEngine_TracyClient PUBLIC TRACY_NO_SAMPLING TRACY_NO_SYSTEM_TRACING)
    endif()

    target_compile_features(CrossEngine_TracyClient PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(CrossEngine_TracyClient PRIVATE /W0 /WX-)
    else()
        target_compile_options(CrossEngine_TracyClient PRIVATE -w)
    endif()

    # Tracy's listen socket + symbol resolution need these Win32 libs.
    if(WIN32)
        target_link_libraries(CrossEngine_TracyClient PUBLIC ws2_32 dbghelp)
    endif()

    add_library(CrossEngine_Tracy INTERFACE)
    add_library(CrossEngine::Tracy ALIAS CrossEngine_Tracy)
    target_link_libraries(CrossEngine_Tracy INTERFACE CrossEngine_TracyClient)


    set(CEE_HAVE_TRACY TRUE PARENT_SCOPE)
elseif(CEE_ENABLE_TRACY)
    message(FATAL_ERROR "Requested TRACY integration unavailable. Check CEE_TRACY_ROOT and its SDK. See cee_independent.md.")
endif()
