cmake_minimum_required(VERSION 3.22)
project(PJES_DS VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(juce)

add_library(pjes_ds_core STATIC
    Source/DSP/DetectorFilters.cpp
    Source/DSP/DeEsserEngine.cpp
    Source/Presets/FactoryPresets.cpp
)

target_include_directories(pjes_ds_core PUBLIC Source)
target_compile_features(pjes_ds_core PUBLIC cxx_std_17)
target_compile_definitions(pjes_ds_core PUBLIC JUCE_USE_CURL=0)

target_link_libraries(pjes_ds_core
    PUBLIC
        juce::juce_core
        juce::juce_dsp
)

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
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
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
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
endif()

if(TARGET PJES_DS)
    target_sources(PJES_DS PRIVATE
        Source/PluginEditor.cpp
        Source/PluginProcessor.cpp
        Source/DSP/DetectorFilters.cpp
        Source/DSP/DeEsserEngine.cpp
        Source/Presets/FactoryPresets.cpp
    )
    target_include_directories(PJES_DS PRIVATE Source)
    target_compile_features(PJES_DS PRIVATE cxx_std_17)
    target_compile_definitions(PJES_DS PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )
    target_link_libraries(PJES_DS
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
    )

    juce_generate_juce_header(PJES_DS)

    if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        set_target_properties(PJES_DS PROPERTIES
            OSX_ARCHITECTURES "x86_64"
            MACOSX_DEPLOYMENT_TARGET "10.13"
        )
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            set_target_properties(PJES_DS PROPERTIES OUTPUT_NAME "PJES DE-ESSER")
        endif()
    endif()
endif()

enable_testing()
juce_add_console_app(pjes_ds_tests
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
)
target_sources(pjes_ds_tests PRIVATE
    Tests/Main.cpp
    Source/PluginProcessor.cpp
)
target_include_directories(pjes_ds_tests PRIVATE Source)
target_compile_features(pjes_ds_tests PRIVATE cxx_std_17)
target_compile_definitions(pjes_ds_tests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JucePlugin_Name=\"PJES_DS\"
)
target_link_libraries(pjes_ds_tests
    PRIVATE
        pjes_ds_core
        juce::juce_audio_utils
)
juce_generate_juce_header(pjes_ds_tests)
add_test(NAME pjes_ds_tests COMMAND pjes_ds_tests)
