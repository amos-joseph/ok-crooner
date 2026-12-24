include(FetchContent)
set(RETROVOX_JUCE_DIR "" CACHE PATH "Use this JUCE checkout instead of downloading it")
if(RETROVOX_JUCE_DIR)
  add_subdirectory("${RETROVOX_JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
else()
  FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a # 9.0.7
    GIT_PROGRESS TRUE)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_binary_data(RetroVoxData NAMESPACE RetroVoxData HEADER_NAME RetroVoxData.h
  SOURCES "${CMAKE_SOURCE_DIR}/data/cmudict.dict")

# Hosts identify the plugin by these two codes. Never change them, even if the product name changes:
# saved projects would no longer find the plugin. RetroVox was the working name and is still used inside the code.
juce_add_plugin(RetroVox
  COMPANY_NAME "OK Crooner"
  PLUGIN_MANUFACTURER_CODE Rvox
  PLUGIN_CODE Rvs1
  BUNDLE_ID org.retrovox.singer
  FORMATS VST3 Standalone
  PRODUCT_NAME "OK Crooner"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Instrument Synth
  NEEDS_WEB_BROWSER FALSE
  NEEDS_CURL FALSE)

target_sources(RetroVox PRIVATE Processor.cpp Editor.cpp VoiceRow.cpp Presets.cpp NoteModel.cpp Examples.cpp PianoRoll.cpp Lyrics.cpp NoteStrip.cpp MidiImport.cpp)
target_compile_definitions(RetroVox PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(RetroVox
  PRIVATE retrovox_engine RetroVoxData juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(BUILD_TESTING)
  juce_add_console_app(RetroVoxNoteTest)
  target_sources(RetroVoxNoteTest PRIVATE NoteModel.cpp PianoRoll.cpp Lyrics.cpp NoteStrip.cpp MidiImport.cpp
    "${CMAKE_SOURCE_DIR}/tests/notes.cpp" "${CMAKE_SOURCE_DIR}/tests/lyrics.cpp" "${CMAKE_SOURCE_DIR}/tests/roll.cpp")
  target_compile_definitions(RetroVoxNoteTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    RV_DICT_PATH="${CMAKE_SOURCE_DIR}/data/cmudict.dict")
  target_link_libraries(RetroVoxNoteTest PRIVATE retrovox_engine juce::juce_gui_basics juce::juce_audio_basics juce::juce_recommended_config_flags)
  add_test(NAME notes COMMAND RetroVoxNoteTest)

  juce_add_console_app(RetroVoxProcessorTest)
  target_sources(RetroVoxProcessorTest PRIVATE "${CMAKE_SOURCE_DIR}/tests/processor.cpp")
  # Uses the plugin's own copy of JUCE, so it needs the same headers and settings, but must not compile JUCE again.
  target_include_directories(RetroVoxProcessorTest PRIVATE $<TARGET_PROPERTY:RetroVox,INCLUDE_DIRECTORIES>)
  target_compile_definitions(RetroVoxProcessorTest PRIVATE $<TARGET_PROPERTY:RetroVox,COMPILE_DEFINITIONS>)
  target_link_libraries(RetroVoxProcessorTest PRIVATE RetroVox retrovox_engine)
  add_test(NAME processor COMMAND RetroVoxProcessorTest)

  juce_add_console_app(RetroVoxHostTest)
  target_sources(RetroVoxHostTest PRIVATE "${CMAKE_SOURCE_DIR}/tests/plugin_host.cpp")
  target_compile_definitions(RetroVoxHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(RetroVoxHostTest PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  add_dependencies(RetroVoxHostTest RetroVox_VST3)
  add_test(NAME plugin COMMAND RetroVoxHostTest "$<TARGET_FILE_DIR:RetroVox_VST3>/../..")
endif()
