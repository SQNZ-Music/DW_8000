cmake_minimum_required(VERSION 3.22)
project(DW8000 VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(JUCE_DIR "" CACHE PATH "Local JUCE checkout (optional)")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.18-security GIT_SHALLOW ON)
  FetchContent_MakeAvailable(juce)
endif()

set(DW_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND DW_FORMATS AU)
endif()

juce_add_plugin(DW8000
  COMPANY_NAME "SQNZ-Music"
  BUNDLE_ID "com.sqnz-music.dw8000"
  PLUGIN_MANUFACTURER_CODE Sqnz
  PLUGIN_CODE Dw80
  FORMATS ${DW_FORMATS}
  PRODUCT_NAME "DW8000"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(DW8000 PRIVATE src/Processor.cpp src/Editor.cpp)
target_compile_definitions(DW8000 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(DW8000 PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

add_executable(dw_tests EXCLUDE_FROM_ALL tests/test.cpp)

juce_add_console_app(dw_plugin_tests PRODUCT_NAME "dw_plugin_tests")
set_target_properties(dw_plugin_tests PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(dw_plugin_tests PRIVATE tests/plugin_test.cpp src/Processor.cpp src/Editor.cpp)
target_compile_definitions(dw_plugin_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(dw_plugin_tests PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
