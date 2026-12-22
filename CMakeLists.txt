cmake_minimum_required(VERSION 3.22)

project(VocalComp VERSION 1.1.1)

# Keep the Windows release usable on machines without the development runtime.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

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

# Celemony ARA SDK (headers + library sources) for the ARA version of Vocal Comp.
FetchContent_Declare(
    ARA_SDK
    GIT_REPOSITORY https://github.com/Celemony/ARA_SDK.git
    GIT_TAG        releases/2.2.0
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES ARA_API ARA_Library
    SOURCE_SUBDIR  not-a-cmake-project
)
FetchContent_MakeAvailable(ARA_SDK)
juce_set_ara_sdk_path("${ara_sdk_SOURCE_DIR}")

set(VOCALCOMP_COMMON_DEFINITIONS
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

#==============================================================================
# Vocal Comp - the comping editor (VST3 + standalone external editor)
option(VOCALCOMP_INSTALL_AFTER_BUILD "Install the main VST3 into the system folder" ON)
juce_add_plugin(VocalComp
    COMPANY_NAME "BenjaAudio"
    BUNDLE_ID com.benjaaudio.vocalcomp
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${VOCALCOMP_INSTALL_AFTER_BUILD}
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
        Source/PluginEditorHelp.cpp
        Source/Help/GuidedTour.cpp
        Source/Help/GuidedTour.h
        Source/Help/LearnPanel.cpp
        Source/Help/LearnPanel.h
        Source/CompEngine.cpp
        Source/CompEngine.h
        Source/TakeLaneComponent.cpp
        Source/TakeLaneComponent.h
        Source/CompLaneComponent.cpp
        Source/CompLaneComponent.h
        Source/BackingLaneComponent.cpp
        Source/BackingLaneComponent.h
        Source/TimelineRuler.cpp
        Source/TimelineRuler.h
        Source/CompToolbar.cpp
        Source/CompToolbar.h
        Source/TransportBar.cpp
        Source/TransportBar.h
        Source/MixcraftStyle.h
        Source/MixcraftIconButton.h
        Source/GridPainter.h
        Source/LaneIconButton.h
        Source/VocLookAndFeel.h
        Source/MixcraftBridge.h
        Source/CompSession.h
)

# Standalone-only: Mixcraft "Edit in external editor" / Link session host
target_sources(VocalComp_Standalone
    PRIVATE
        Source/VocalCompStandalone.cpp
)

target_compile_definitions(VocalComp
    PUBLIC
        ${VOCALCOMP_COMMON_DEFINITIONS}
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

#==============================================================================
# Vocal Comp Link - small VST3 that lives in the DAW: picks takes, launches
# Vocal Comp, and brings the finished comp back in sync.
juce_add_plugin(VocalCompLink
    COMPANY_NAME "BenjaAudio"
    BUNDLE_ID com.benjaaudio.vocalcomplink
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Bnja
    PLUGIN_CODE Vcln
    FORMATS VST3
    PRODUCT_NAME "Vocal Comp Link"
    VST3_CATEGORIES "Fx|Tools"
)

target_sources(VocalCompLink
    PRIVATE
        Source/Link/LinkProcessor.cpp
        Source/Link/LinkProcessor.h
        Source/Link/LinkEditor.cpp
        Source/Link/LinkEditor.h
        Source/Link/LinkEditorHelp.cpp
        Source/Help/GuidedTour.cpp
        Source/Help/GuidedTour.h
        Source/Help/LearnPanel.cpp
        Source/Help/LearnPanel.h
        Source/CompSession.h
        Source/VocLookAndFeel.h
)

target_compile_definitions(VocalCompLink
    PUBLIC
        ${VOCALCOMP_COMMON_DEFINITIONS}
)

target_link_libraries(VocalCompLink
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

#==============================================================================
# Vocal Comp ARA - comping inside ARA hosts (Mixcraft 9+, Studio One, ...):
# the DAW hands the plug-in its clips directly, so nothing is exported.
juce_add_plugin(VocalCompARA
    COMPANY_NAME "BenjaAudio"
    BUNDLE_ID com.benjaaudio.vocalcompara
    COMPANY_WEBSITE "https://www.example.com/benjaaudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    IS_ARA_EFFECT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Bnja
    PLUGIN_CODE Vcar
    FORMATS VST3
    PRODUCT_NAME "Vocal Comp ARA"
    VST3_CATEGORIES "Fx|Tools"
)

target_sources(VocalCompARA
    PRIVATE
        Source/ARA/CompRanges.h
        Source/ARA/AraCompDocument.cpp
        Source/ARA/AraCompDocument.h
        Source/ARA/AraProcessor.cpp
        Source/ARA/AraProcessor.h
        Source/ARA/AraEditor.cpp
        Source/ARA/AraEditor.h
        Source/ARA/AraEditorHelp.cpp
        Source/ARA/AraViews.cpp
        Source/ARA/AraViews.h
        Source/Help/GuidedTour.cpp
        Source/Help/GuidedTour.h
        Source/Help/LearnPanel.cpp
        Source/Help/LearnPanel.h
        Source/VocLookAndFeel.h
)

target_compile_definitions(VocalCompARA
    PUBLIC
        ${VOCALCOMP_COMMON_DEFINITIONS}
        _SILENCE_CXX17_ITERATOR_BASE_CLASS_DEPRECATION_WARNING
)

target_link_libraries(VocalCompARA
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

#==============================================================================
# Exercise the same processor and editor as the insert against a local project.
add_executable(MixcraftCheck EXCLUDE_FROM_ALL Tests/MixcraftCheck.cpp)
target_include_directories(MixcraftCheck PRIVATE "${juce_SOURCE_DIR}/modules")
target_compile_definitions(MixcraftCheck PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_libraries(MixcraftCheck PRIVATE VocalComp)

# Unit tests:  cmake --build build --config Release --target VocalCompTests
juce_add_console_app(VocalCompTests PRODUCT_NAME "VocalCompTests")

target_sources(VocalCompTests
    PRIVATE
        Tests/VocalCompTests.cpp
        Source/CompEngine.cpp
)

target_compile_definitions(VocalCompTests
    PRIVATE
        ${VOCALCOMP_COMMON_DEFINITIONS}
        JUCE_UNIT_TESTS=1
)

target_link_libraries(VocalCompTests
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
