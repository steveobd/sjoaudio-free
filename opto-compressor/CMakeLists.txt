cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Oldest macOS the plugin runs on")
project(OptoCompressor VERSION 0.2.1 LANGUAGES C CXX OBJC OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Plugin identity. Logic finds the plugin in saved projects by the two codes,
# so changing them later makes existing projects lose it.
set(OPTOCOMP_PRODUCT_NAME "Opto Compressor" CACHE STRING "Name shown in Logic")
set(OPTOCOMP_COMPANY_NAME "SJO Audio" CACHE STRING "Manufacturer shown in Logic")
set(OPTOCOMP_BUNDLE_ID "com.sjoaudio.optocompressor" CACHE STRING "Bundle identifier")
set(OPTOCOMP_MANUFACTURER_CODE "Sjoa" CACHE STRING "4 characters, first one uppercase")
set(OPTOCOMP_PLUGIN_CODE "Optc" CACHE STRING "4 characters, at least one uppercase")

# The compressor itself: plain C++, no JUCE.
add_library(optocomp_core STATIC
    src/core/OptoCell.cpp
    src/core/OptoCompressor.cpp
    src/core/TubeAmplifier.cpp)
target_include_directories(optocomp_core PUBLIC src)
target_compile_options(optocomp_core PRIVATE -Wall -Wextra -Wconversion)

enable_testing()
add_executable(optocomp_tests tests/OptoCompressorTests.cpp)
target_link_libraries(optocomp_tests PRIVATE optocomp_core)
add_test(NAME optocomp_tests COMMAND optocomp_tests)

include(FetchContent)
FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.7.tar.gz
    URL_HASH SHA256=3c05d36036cd218d4102183e202175a73560b97b083ae3b31a39e02ea012d4d9
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(OptoCompressor
    PRODUCT_NAME "${OPTOCOMP_PRODUCT_NAME}"
    COMPANY_NAME "${OPTOCOMP_COMPANY_NAME}"
    BUNDLE_ID "${OPTOCOMP_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE "${OPTOCOMP_MANUFACTURER_CODE}"
    PLUGIN_CODE "${OPTOCOMP_PLUGIN_CODE}"
    FORMATS AU
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(OptoCompressor PRIVATE
    src/plugin/OversampledCompressor.cpp
    src/plugin/Parameters.cpp
    src/plugin/PluginProcessor.cpp
    src/plugin/ui/Drawing.cpp
    src/plugin/ui/Knob.cpp
    src/plugin/ui/PluginEditor.cpp
    src/plugin/ui/ToggleSwitch.cpp
    src/plugin/ui/VuMeter.cpp)
target_include_directories(OptoCompressor PRIVATE src/plugin)

target_compile_definitions(OptoCompressor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(OptoCompressor
    PRIVATE
        optocomp_core
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Drives the whole plugin without a host. Given a .png path, it saves a picture of the interface instead;
# a second argument of 1 shows Limit mode with dirt turned up.
add_executable(optocomp_plugin_tests tests/PluginTests.cpp)
target_include_directories(optocomp_plugin_tests PRIVATE $<TARGET_PROPERTY:OptoCompressor,INCLUDE_DIRECTORIES>)
target_compile_definitions(optocomp_plugin_tests PRIVATE $<TARGET_PROPERTY:OptoCompressor,COMPILE_DEFINITIONS>)
target_link_libraries(optocomp_plugin_tests PRIVATE OptoCompressor)
add_test(NAME optocomp_plugin_tests COMMAND optocomp_plugin_tests)
