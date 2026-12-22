cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(PULSO8 VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)

if(DEFINED JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(PULSO8
  PRODUCT_NAME "PULSO-8"
  COMPANY_NAME "Mirko"
  BUNDLE_ID "it.mirko.pulso8"
  PLUGIN_MANUFACTURER_CODE Mrko
  PLUGIN_CODE Pls8
  FORMATS ${FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_WEB_BROWSER TRUE
  NEEDS_WEBVIEW2 TRUE
  MICROPHONE_PERMISSION_ENABLED TRUE
  VST3_CATEGORIES Instrument Drum)

# l'interfaccia e' la stessa pagina della versione web (generata da build.py)
juce_add_binary_data(PULSO8_UI SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../dist/PULSO-8.html)

target_sources(PULSO8 PRIVATE Processor.cpp Editor.cpp)
target_compile_definitions(PULSO8 PUBLIC
  JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
target_link_libraries(PULSO8
  PRIVATE PULSO8_UI juce::juce_audio_utils juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

option(PULSO8_TESTS "Compila la prova del plugin" OFF)
if(PULSO8_TESTS)
  add_executable(pulso8_test ../tests/plugin.cpp)
  target_link_libraries(pulso8_test PRIVATE PULSO8)
  target_include_directories(pulso8_test PRIVATE $<TARGET_PROPERTY:PULSO8,INCLUDE_DIRECTORIES>)
  target_compile_definitions(pulso8_test PRIVATE $<TARGET_PROPERTY:PULSO8,COMPILE_DEFINITIONS>)
endif()
