cmake_minimum_required(VERSION 3.22)

# Runtime estático en Windows: el VST3 no depende del "Visual C++ Redistributable".
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(TrapVoicePro VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TVP_BUILD_TESTS "Compilar las pruebas automáticas" ON)

# JUCE se descarga solo, con la versión fijada para que la compilación sea repetible.
# Para usar una copia local: -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/ruta/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(TrapVoicePro
    PRODUCT_NAME              "TRAP VOICE PRO"
    COMPANY_NAME              "TrapVoice"
    PLUGIN_MANUFACTURER_CODE  Trvc
    PLUGIN_CODE               Tvp1
    FORMATS                   VST3
    VST3_CATEGORIES           Fx
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE)

target_sources(TrapVoicePro PRIVATE
    Source/Parameters.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(TrapVoicePro PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(TrapVoicePro
    PRIVATE
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(TVP_BUILD_TESTS)
    enable_testing()
    add_executable(TvpTests Tests/TestMain.cpp)
    # Las pruebas usan exactamente el mismo código compilado que el plugin.
    target_link_libraries(TvpTests PRIVATE TrapVoicePro)
    target_compile_definitions(TvpTests PRIVATE $<TARGET_PROPERTY:TrapVoicePro,COMPILE_DEFINITIONS>)
    target_include_directories(TvpTests PRIVATE Source $<TARGET_PROPERTY:TrapVoicePro,INCLUDE_DIRECTORIES>)
    add_test(NAME TvpTests COMMAND TvpTests)
endif()
