cmake_minimum_required(VERSION 3.22)

project(Synthinking VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(SYNTHINKING_BUILD_TOOLS "Build the offline render/test tool" ON)

# JUCE: usa -DJUCE_DIR=/ruta/a/JUCE para una copia local; si no, se descarga.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(SYNTHINKING_SOURCES
    Source/Params.cpp
    Source/PresetBank.cpp
    Source/Engine.cpp
    Source/ai/ChatAgent.cpp
    Source/ui/ChatPanel.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

set(SYNTHINKING_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=1
    JUCE_LOAD_CURL_SYMBOLS_LAZILY=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

juce_add_plugin(Synthinking
    COMPANY_NAME "Synthinking"
    BUNDLE_ID "com.synthinking.synthinking"
    PLUGIN_MANUFACTURER_CODE Snth
    PLUGIN_CODE Sthk
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Synthinking"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Synthinking necesita el micrófono/entrada de audio para convertir tu instrumento en synth."
    VST3_CATEGORIES Fx Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Synthinking PRIVATE ${SYNTHINKING_SOURCES})
target_include_directories(Synthinking PRIVATE Source)
target_compile_definitions(Synthinking PUBLIC ${SYNTHINKING_DEFINITIONS})

target_link_libraries(Synthinking
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Herramienta de línea de comandos: renderiza una interpretación sintética a través
# de los presets, comprueba NaN/clipping/CPU y escribe WAVs de ejemplo.
if(SYNTHINKING_BUILD_TOOLS)
    juce_add_console_app(SynthinkingRender PRODUCT_NAME "SynthinkingRender")
    target_sources(SynthinkingRender PRIVATE tests/Render.cpp ${SYNTHINKING_SOURCES})
    target_include_directories(SynthinkingRender PRIVATE Source)
    target_compile_definitions(SynthinkingRender PRIVATE ${SYNTHINKING_DEFINITIONS}
        JucePlugin_Name="Synthinking" JucePlugin_Build_Standalone=0)
    target_link_libraries(SynthinkingRender PRIVATE
        juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
