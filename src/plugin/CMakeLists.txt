include(FetchContent)
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/.deps")
FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(juce)

juce_add_binary_data(fd17_fonts NAMESPACE fonts SOURCES
    ${CMAKE_SOURCE_DIR}/assets/fonts/ArchivoExpanded-ExtraBold.ttf
    ${CMAKE_SOURCE_DIR}/assets/fonts/Archivo-Medium.ttf
    ${CMAKE_SOURCE_DIR}/assets/fonts/MartianMono-Medium.ttf)

set(FD17_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Controls.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Editor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Field.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/FieldPaint.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/HistoryStrip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Library.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Panes.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Parameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Processor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ReducedMotion.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Settings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Style.cpp)

set(FD17_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0) # or Live would see 2000 extra parameters

# An instrument, though it makes no sound: that is what a MIDI track in Live feeds notes to.
juce_add_plugin(RtFd17
    PRODUCT_NAME "RT-FD17"
    COMPANY_NAME "RAWT"
    BUNDLE_ID "com.rawt.rt-fd17"
    PLUGIN_MANUFACTURER_CODE Rawt
    PLUGIN_CODE Fd17
    FORMATS VST3
    VST3_CATEGORIES Instrument
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_SYNTH TRUE)
target_sources(RtFd17 PRIVATE ${FD17_SOURCES})
target_compile_definitions(RtFd17 PUBLIC ${FD17_DEFINITIONS})
target_link_libraries(RtFd17
    PRIVATE fd17_dsp fd17_fonts juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Loads the built .vst3 the way a DAW does and checks the notes it sends.
juce_add_console_app(fd17_hostcheck PRODUCT_NAME "fd17_hostcheck")
target_sources(fd17_hostcheck PRIVATE ${CMAKE_SOURCE_DIR}/tools/HostCheck.cpp ${FD17_SOURCES})
target_compile_definitions(fd17_hostcheck PRIVATE ${FD17_DEFINITIONS} JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(fd17_hostcheck
    PRIVATE fd17_dsp fd17_fonts juce::juce_audio_utils juce::juce_recommended_config_flags)
