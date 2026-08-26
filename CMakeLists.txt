cmake_minimum_required(VERSION 3.22)

project(VocalComp VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VocalComp
    COMPANY_NAME "BenjaAudio"
    BUNDLE_ID com.benjaaudio.vocalcomp
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Bnja
    PLUGIN_CODE Vcmp
    FORMATS VST3 Standalone
    PRODUCT_NAME "Vocal Comp"
    VST3_CATEGORIES "Fx|Tools"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
)

target_sources(VocalComp
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/CompEngine.cpp
        Source/CompEngine.h
        Source/TakeLaneComponent.cpp
        Source/TakeLaneComponent.h
        Source/TimelineRuler.cpp
        Source/TimelineRuler.h
        Source/CompToolbar.cpp
        Source/CompToolbar.h
        Source/LaneIconButton.h
        Source/VocLookAndFeel.h
        Source/MixcraftBridge.h
)

# Standalone-only: Mixcraft "Edit in external editor" host
target_sources(VocalComp_Standalone
    PRIVATE
        Source/VocalCompStandalone.cpp
)

target_compile_definitions(VocalComp
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
)

target_link_libraries(VocalComp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
