cmake_minimum_required(VERSION 3.22)

project(PJES_DS VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Platform configuration
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(CMAKE_OSX_ARCHITECTURES "x86_64" CACHE STRING "macOS architecture" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version" FORCE)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "PJES DS requires 64-bit Windows.")
    endif()
else()
    message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

# JUCE
include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.6
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(JUCE)

# Shared DSP and preset library
add_library(pjes_ds_core STATIC
    Source/DSP/DetectorFilters.cpp
    Source/DSP/DeEsserEngine.cpp
    Source/Presets/FactoryPresets.cpp
)

target_include_directories(pjes_ds_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_features(pjes_ds_core PUBLIC cxx_std_17)

target_compile_definitions(pjes_ds_core
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(pjes_ds_core
    PUBLIC
        juce::juce_core
        juce::juce_dsp
)

# Windows x64 VST3
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    juce_add_plugin(PJES_DS
        COMPANY_NAME "PJES Technologies"
        BUNDLE_ID "com.pjestechnologies.pjesds"
        PLUGIN_MANUFACTURER_CODE PJes
        PLUGIN_CODE PjDS
        FORMATS VST3
        PRODUCT_NAME "PJES DE-ESSER"
        COPY_PLUGIN_AFTER_BUILD FALSE
        MICROPHONE_PERMISSION_ENABLED FALSE
    )

# macOS Intel AU
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    juce_add_plugin(PJES_DS
        COMPANY_NAME "PJES Technologies"
        BUNDLE_ID "com.pjestechnologies.pjesds"
        PLUGIN_MANUFACTURER_CODE PJes
        PLUGIN_CODE PjDS
        FORMATS AU
        PRODUCT_NAME "PJES DE-ESSER"
        COPY_PLUGIN_AFTER_BUILD FALSE
        AU_MAIN_TYPE kAudioUnitType_Effect
        MICROPHONE_PERMISSION_ENABLED FALSE
    )
endif()

# Plugin target exists only on supported shipping platforms.
if(TARGET PJES_DS)
    target_sources(PJES_DS PRIVATE
        Source/PluginEditor.cpp
        Source/PluginProcessor.cpp
    )

    target_include_directories(PJES_DS PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    )

    target_compile_features(PJES_DS PRIVATE cxx_std_17)

    target_compile_definitions(PJES_DS PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )

    target_link_libraries(PJES_DS
        PRIVATE
            pjes_ds_core
            juce::juce_audio_utils
    )

    juce_generate_juce_header(PJES_DS)
endif()

# Validation executable.
# The processor is compiled here because tests exercise APVTS and state handling.
enable_testing()

juce_add_console_app(pjes_ds_tests
    PRODUCT_NAME "PJES DS Tests"
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
)

target_sources(pjes_ds_tests PRIVATE
    Tests/Main.cpp
    Source/PluginProcessor.cpp
)

target_include_directories(pjes_ds_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_features(pjes_ds_tests PRIVATE cxx_std_17)

target_compile_definitions(pjes_ds_tests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JucePlugin_Name="PJES DE-ESSER"
)

target_link_libraries(pjes_ds_tests
    PRIVATE
        pjes_ds_core
        juce::juce_audio_utils
)

juce_generate_juce_header(pjes_ds_tests)

add_test(
    NAME pjes_ds_tests
    COMMAND pjes_ds_tests
)

message(STATUS "PJES DS platform: ${CMAKE_SYSTEM_NAME}")
message(STATUS "PJES DS version: ${PROJECT_VERSION}")
