# The JUCE plugin: VST3 and standalone, plus AU on macOS.
if(MS50_JUCE_PATH)
    add_subdirectory(${MS50_JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.8
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(MS50_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND MS50_FORMATS AU)
endif()

juce_add_plugin(MS50
    PRODUCT_NAME "MS-50"
    COMPANY_NAME "Contenu"
    BUNDLE_ID "nl.contenu.ms50"
    PLUGIN_MANUFACTURER_CODE Cntn
    PLUGIN_CODE Ms50
    FORMATS ${MS50_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Contenu house typefaces, and Passion One for the type number on the panel (SIL Open Font License, see third_party/fonts).
juce_add_binary_data(Ms50Fonts HEADER_NAME FontData.h NAMESPACE FontData SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/Inter-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/Inter-SemiBold.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/InterDisplay-SemiBold.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/JetBrainsMono-Medium.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/PassionOne-Bold.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/PassionOne-OFL.txt
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/Inter-OFL.txt
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/JetBrainsMono-OFL.txt)
set_target_properties(Ms50Fonts PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

# The owner's manual (docs/manual, built by docs/manual/build.py) travels inside the plugin: the menu opens it on any install.
juce_add_binary_data(Ms50Manual HEADER_NAME ManualData.h NAMESPACE ManualData SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/docs/MS-50-Manual.pdf)
set_target_properties(Ms50Manual PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

set(MS50_PLUGIN_SOURCES
    plugin/PluginProcessor.cpp
    plugin/PluginEditor.cpp
    contenu/ui/Brand.cpp
    contenu/ui/Deck.cpp
    contenu/ui/Standalone.cpp)
set(MS50_PLUGIN_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    MS50_COMMIT="${MS50_COMMIT}")

target_sources(MS50 PRIVATE ${MS50_PLUGIN_SOURCES})
target_include_directories(MS50 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(MS50 PUBLIC ${MS50_PLUGIN_DEFS})
target_link_libraries(MS50
    PRIVATE ms50_core Ms50Fonts Ms50Manual juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

# Headless tools on the same sources: ui_snapshot (pictures of the editor) and plugin_tests (ctest).
foreach(tool ui_snapshot plugin_tests)
    if(tool STREQUAL "ui_snapshot" AND NOT MS50_BUILD_SNAPSHOT)
        continue()
    endif()
    juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
    target_sources(${tool} PRIVATE tools/${tool}.cpp ${MS50_PLUGIN_SOURCES})
    target_include_directories(${tool} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(${tool} PRIVATE ${MS50_PLUGIN_DEFS} JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Name="MS-50" JucePlugin_Desc="MS-50" JucePlugin_Manufacturer="Contenu"
        JucePlugin_ManufacturerCode=0x436e746e JucePlugin_PluginCode=0x4d733530
        JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0
        JucePlugin_VersionCode=0x100 JucePlugin_VersionString="${PROJECT_VERSION}"
        JucePlugin_Build_Standalone=1)
    target_link_libraries(${tool} PRIVATE ms50_core Ms50Fonts Ms50Manual juce::juce_audio_utils juce::juce_recommended_config_flags)
endforeach()
add_test(NAME plugin_tests COMMAND plugin_tests)
