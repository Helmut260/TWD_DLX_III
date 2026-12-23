cmake_minimum_required(VERSION 3.22)

project(TWD_DLX_III VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(TWD_BUILD_TESTS "Build the standalone DSP smoke tests (no JUCE needed)" OFF)
option(TWD_ENABLE_LTO  "Link time optimisation of the plugin (much slower to link; the DSP core is one translation unit and gains nothing from it)" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

#------------------------------------------------------------------------------
# Optimization flags (applied to the DSP core and, via twd_dsp, to the whole plugin so that all
# translation units are compiled for the same instruction set)
#------------------------------------------------------------------------------
option(TWD_ENABLE_AVX2 "Compile for AVX2 + FMA (x86-64 CPUs from 2013 on; Intel Haswell / AMD Excavator or newer)" ON)

add_library(twd_optimization INTERFACE)

string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" TWD_ARCH)
set(TWD_IS_X86_64 FALSE)
if(TWD_ARCH MATCHES "x86_64|amd64|x64")
    set(TWD_IS_X86_64 TRUE)
endif()

# Visual Studio generator: compile the files of one target in parallel (Ninja does that on its own)
if(MSVC AND CMAKE_GENERATOR MATCHES "Visual Studio")
    add_compile_options(/MP)
endif()

if(MSVC)
    target_compile_options(twd_optimization INTERFACE $<$<CONFIG:Release>:/O2;/Oi;/Ot>)
    if(TWD_ENABLE_AVX2 AND TWD_IS_X86_64)
        target_compile_options(twd_optimization INTERFACE /arch:AVX2)
    endif()
else()
    target_compile_options(twd_optimization INTERFACE
        $<$<CONFIG:Release>:-O3>
        -fno-math-errno          # sqrt/floor/... are inlined, no errno handling
        -fno-trapping-math       # no FP exceptions: allows better scheduling
        -ffp-contract=fast)      # fused multiply-add across statements
    # Apple builds are universal (arm64 + x86_64): arm64 has FMA/NEON built in, the x86_64 slice stays generic
    if(TWD_ENABLE_AVX2 AND TWD_IS_X86_64 AND NOT APPLE)
        target_compile_options(twd_optimization INTERFACE -mavx2 -mfma)
    endif()
endif()

#------------------------------------------------------------------------------
# DSP core (JUCE independent) + smoke tests
#------------------------------------------------------------------------------
add_library(twd_dsp STATIC Source/dsp/TwdDlx.cpp)
target_include_directories(twd_dsp PUBLIC Source)
target_link_libraries(twd_dsp PUBLIC twd_optimization)

if(TWD_BUILD_TESTS)
    add_executable(dsp_benchmark tools/dsp_benchmark.cpp)
    target_link_libraries(dsp_benchmark PRIVATE twd_dsp)

    add_executable(dsp_smoke_test tests/dsp_smoke_test.cpp)
    target_link_libraries(dsp_smoke_test PRIVATE twd_dsp)
    enable_testing()
    add_test(NAME dsp_smoke_test COMMAND dsp_smoke_test)
endif()

#------------------------------------------------------------------------------
# JUCE
#------------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

#------------------------------------------------------------------------------
# Plugin
#------------------------------------------------------------------------------
juce_add_plugin(TWD_DLX_III
    COMPANY_NAME                "Helmut Keller Audio"
    PRODUCT_NAME                "TWD DLX III"
    BUNDLE_ID                   com.helmutkelleraudio.twddlx3
    PLUGIN_MANUFACTURER_CODE    Hkau
    PLUGIN_CODE                 Twd3
    VERSION                     ${PROJECT_VERSION}
    FORMATS                     VST3            # add "Standalone" for a test application
    VST3_CATEGORIES             Fx Distortion
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE)

# plugin sources (shared with the test / tool targets below)
set(TWD_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/PluginInfo.h
    Source/Gui/Theme.h
    Source/Gui/LookAndFeel.h
    Source/Gui/Widgets.cpp
    Source/Gui/WinUtil.cpp
    Source/Gui/WinUtil.h
    Source/Gui/Widgets.h)

target_sources(TWD_DLX_III PRIVATE ${TWD_PLUGIN_SOURCES})

# VST3 parameter IDs: by default JUCE derives a hash from each parameter name, "legacy" IDs are simply 0, 1, 2 ...
# (the parameter index). Some hosts only follow parameter changes made in the plugin window with such IDs.
option(TWD_LEGACY_PARAM_IDS "Use index based VST3 parameter IDs" ON)

target_compile_definitions(TWD_DLX_III PUBLIC
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=$<BOOL:${TWD_LEGACY_PARAM_IDS}>
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# Only the modules that are really used (audio_utils would also compile audio_devices, audio_formats and
# gui_extra, which makes the build several minutes slower).
target_link_libraries(TWD_DLX_III
    PRIVATE
        twd_dsp
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(TWD_ENABLE_LTO)
    target_link_libraries(TWD_DLX_III PUBLIC juce::juce_recommended_lto_flags)
endif()

#------------------------------------------------------------------------------
# Headless tests of the plugin (layouts, mono/stereo, state, presets, GUI controls) and a tool that
# renders the GUI into PNG files
#------------------------------------------------------------------------------
if(TWD_BUILD_TESTS)
    foreach(tool TWD_processor_test TWD_gui_render)
        juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
        target_include_directories(${tool} PRIVATE Source)
        target_compile_definitions(${tool} PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_MODAL_LOOPS_PERMITTED=1      # the tests pump the message loop (MessageManager::runDispatchLoopUntil)
            JucePlugin_Name="TWD_DLX_III")
        target_link_libraries(${tool} PRIVATE
            twd_dsp
            juce::juce_audio_processors
            juce::juce_gui_basics
            juce::juce_recommended_config_flags)
    endforeach()

    target_sources(TWD_processor_test PRIVATE tests/processor_test.cpp ${TWD_PLUGIN_SOURCES})
    target_sources(TWD_gui_render     PRIVATE tools/render_gui.cpp     ${TWD_PLUGIN_SOURCES})
    add_test(NAME processor_test COMMAND TWD_processor_test)
endif()
