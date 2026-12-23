cmake_minimum_required(VERSION 3.22)
project(FallingNotes VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)

# Uses a local JUCE if you pass -DJUCE_DIR=/path/to/JUCE, otherwise downloads it.
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                       GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_gui_app(FallingNotes PRODUCT_NAME "Falling Notes")
# Made by Songs/make_songs.ps1, except OdeToJoy.mid
juce_add_binary_data(Songs SOURCES
  Songs/HotCrossBuns.mid Songs/MaryHadALittleLamb.mid Songs/AuClairDeLaLune.mid Songs/LightlyRow.mid
  Songs/OdeToJoy.mid Songs/TwinkleTwinkle.mid Songs/FrereJacques.mid Songs/LondonBridge.mid
  Songs/WhenTheSaints.mid Songs/JingleBells.mid Songs/AmazingGrace.mid)
target_sources(FallingNotes PRIVATE Source/Main.cpp)
target_compile_definitions(FallingNotes PRIVATE
  $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>
  JUCE_PLUGINHOST_VST3=1
  $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0)
target_link_libraries(FallingNotes PRIVATE
  Songs
  juce::juce_audio_utils
  juce::juce_audio_processors
  PUBLIC juce::juce_recommended_config_flags)
