# Shared JUCE static library so JUCE module .cpp files compile only once across all tests.
add_library(FallingNotesTestRuntime STATIC test_juce.cpp)
target_compile_definitions(FallingNotesTestRuntime PUBLIC
  $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>
  JUCE_PLUGINHOST_VST3=1
  $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>
  JUCE_STANDALONE_APPLICATION=1
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
  JUCE_MODULE_AVAILABLE_juce_audio_basics=1
  JUCE_MODULE_AVAILABLE_juce_audio_devices=1
  JUCE_MODULE_AVAILABLE_juce_audio_formats=1
  JUCE_MODULE_AVAILABLE_juce_audio_processors=1
  JUCE_MODULE_AVAILABLE_juce_audio_processors_headless=1
  JUCE_MODULE_AVAILABLE_juce_audio_utils=1
  JUCE_MODULE_AVAILABLE_juce_core=1
  JUCE_MODULE_AVAILABLE_juce_data_structures=1
  JUCE_MODULE_AVAILABLE_juce_events=1
  JUCE_MODULE_AVAILABLE_juce_graphics=1
  JUCE_MODULE_AVAILABLE_juce_gui_basics=1
  JUCE_MODULE_AVAILABLE_juce_gui_extra=1
  FALLING_NOTES_TEST=1
  FALLING_NOTES_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

target_include_directories(FallingNotesTestRuntime PUBLIC
  "${CMAKE_SOURCE_DIR}/Source"
  "$<TARGET_PROPERTY:juce::juce_core,INTERFACE_INCLUDE_DIRECTORIES>")

target_link_libraries(FallingNotesTestRuntime
  PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
  PUBLIC
    Songs
    PianoData
    juce::juce_recommended_config_flags)

if(MSVC)
  target_compile_options(FallingNotesTestRuntime PUBLIC /bigobj)
endif()

set(FALLING_NOTES_LOGIC_TESTS
  fin
  glow
  lib
  lim
  mem
  parts
  ped
  plan
  sheet
  sl
  songs
  stars
  state
  t
  tempo
  tim
  vel)

set(FALLING_NOTES_GUI_TESTS
  arps
  chords
  classic
  drill
  ears
  fade
  fixes
  grand
  hands
  heart
  looping
  several
  kept
  notes
  edit
  input
  layout
  load
  look
  memtest
  met
  named
  pair
  pedpic
  planrun
  read
  scale
  scrub
  secnames
  size
  resume
  skip
  smooth
  stats
  take
  tour
  wait
  welcome)

set(ALL_TEST_TARGETS)
foreach(name IN LISTS FALLING_NOTES_LOGIC_TESTS FALLING_NOTES_GUI_TESTS)
  set(tgt "test_${name}")
  add_executable(${tgt} "${name}.cpp")
  target_compile_definitions(${tgt} PRIVATE
    FALLING_NOTES_SETTINGS_FOLDER="Falling Notes Test ${name}")
  target_link_libraries(${tgt} PRIVATE FallingNotesTestRuntime)
  add_test(NAME ${name} COMMAND ${tgt})
  list(APPEND ALL_TEST_TARGETS ${tgt})
endforeach()

# About as in a published version
target_compile_definitions(test_layout PRIVATE TEACHMEPIANO_ITCH_PAGE="name/teachmepiano" TEACHMEPIANO_VERSION="0.1.0.3")

add_custom_target(tests DEPENDS ${ALL_TEST_TARGETS})

# The icon and the pictures for itch.io. Built only when asked for.
add_executable(itch_pictures EXCLUDE_FROM_ALL itch_pictures.cpp)
target_compile_definitions(itch_pictures PRIVATE FALLING_NOTES_SETTINGS_FOLDER="Falling Notes Test itch")
target_link_libraries(itch_pictures PRIVATE FallingNotesTestRuntime)

# The banner and background of the itch.io page. Run it from the project's folder.
add_executable(itch_banner EXCLUDE_FROM_ALL itch_banner.cpp)
target_link_libraries(itch_banner PRIVATE FallingNotesTestRuntime)
