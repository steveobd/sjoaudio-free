cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Oldest macOS the plugin runs on")
project(RedFuzz VERSION 1.0.1 LANGUAGES C CXX OBJC OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Plugin identity. Logic finds the plugin in saved projects by the two codes,
# so changing them later makes existing projects lose it.
set(REDFUZZ_PRODUCT_NAME "Red Fuzz" CACHE STRING "Name shown in Logic")
set(REDFUZZ_COMPANY_NAME "SJO Audio" CACHE STRING "Manufacturer shown in Logic")
set(REDFUZZ_BUNDLE_ID "com.sjoaudio.redfuzz" CACHE STRING "Bundle identifier")
set(REDFUZZ_MANUFACTURER_CODE "Sjoa" CACHE STRING "4 characters, first one uppercase")
set(REDFUZZ_PLUGIN_CODE "Redf" CACHE STRING "4 characters, at least one uppercase")

# The pedal itself: plain C++, no JUCE.
add_library(redfuzz_core STATIC
    src/core/CouplingNetwork.cpp
    src/core/FuzzCircuit.cpp
    src/core/FuzzPedal.cpp
    src/core/MidsFilter.cpp
    src/core/TransistorStage.cpp
    src/core/TubeStage.cpp)
target_include_directories(redfuzz_core PUBLIC src)
target_compile_options(redfuzz_core PRIVATE -Wall -Wextra -Wconversion)

enable_testing()
add_executable(redfuzz_tests tests/FuzzPedalTests.cpp)
target_link_libraries(redfuzz_tests PRIVATE redfuzz_core)
add_test(NAME redfuzz_tests COMMAND redfuzz_tests)

include(FetchContent)
FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.7.tar.gz
    URL_HASH SHA256=3c05d36036cd218d4102183e202175a73560b97b083ae3b31a39e02ea012d4d9
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(RedFuzz
    PRODUCT_NAME "${REDFUZZ_PRODUCT_NAME}"
    COMPANY_NAME "${REDFUZZ_COMPANY_NAME}"
    BUNDLE_ID "${REDFUZZ_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE "${REDFUZZ_MANUFACTURER_CODE}"
    PLUGIN_CODE "${REDFUZZ_PLUGIN_CODE}"
    FORMATS AU
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)

# The interface's pictures, rendered by design/pedal.py.
juce_add_binary_data(redfuzz_art SOURCES assets/panel.zip)

target_sources(RedFuzz PRIVATE
    src/plugin/OversampledDistortion.cpp
    src/plugin/Parameters.cpp
    src/plugin/PluginProcessor.cpp
    src/plugin/ui/Footswitch.cpp
    src/plugin/ui/Knob.cpp
    src/plugin/ui/PluginEditor.cpp
    src/plugin/ui/RenderedPanelArt.cpp
    src/plugin/ui/Tube.cpp)
target_include_directories(RedFuzz PRIVATE src/plugin)

target_compile_definitions(RedFuzz PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(RedFuzz
    PRIVATE
        redfuzz_art
        redfuzz_core
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Drives the whole plugin without a host. Given a .png path, it saves a picture of the interface instead;
# a second argument from 0 to 1 turns up the tube, and a third scales the window.
add_executable(redfuzz_plugin_tests tests/PluginTests.cpp)
target_include_directories(redfuzz_plugin_tests PRIVATE $<TARGET_PROPERTY:RedFuzz,INCLUDE_DIRECTORIES>)
target_compile_definitions(redfuzz_plugin_tests PRIVATE $<TARGET_PROPERTY:RedFuzz,COMPILE_DEFINITIONS>)
target_link_libraries(redfuzz_plugin_tests PRIVATE RedFuzz)
add_test(NAME redfuzz_plugin_tests COMMAND redfuzz_plugin_tests)
