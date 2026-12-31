cmake_minimum_required(VERSION 3.22)
project(TeachMePiano VERSION 0.1.5 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
# Microsoft's C++ runtime goes into the .exe: many PCs do not have it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Uses a local JUCE if you pass -DJUCE_DIR=/path/to/JUCE, otherwise downloads it.
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                       GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_gui_app(TeachMePiano
  PRODUCT_NAME "TeachMePiano"
  BUNDLE_ID io.github.codesmith12.teachmepiano
  ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/itch/icon.png")
# Beginner songs: made by Songs/make_songs.ps1, except OdeToJoy.mid. The others: Songs/convert_classics.pl
juce_add_binary_data(Songs SOURCES
  Songs/HotCrossBuns.mid Songs/MaryHadALittleLamb.mid Songs/AuClairDeLaLune.mid Songs/LightlyRow.mid
  Songs/OdeToJoy.mid Songs/TwinkleTwinkle.mid Songs/FrereJacques.mid Songs/LondonBridge.mid
  Songs/WhenTheSaints.mid Songs/JingleBells.mid Songs/AmazingGrace.mid
  Songs/OldFrenchSong.mid Songs/ForeignLands.mid Songs/BurgmullerArabesque.mid Songs/PreludeInC.mid
  Songs/Gymnopedie1.mid Songs/PreludeInA.mid Songs/PreludeInEMinor.mid Songs/BurgmullerBallade.mid
  Songs/SonatinaMinuet.mid Songs/FurElise.mid Songs/Entertainer.mid Songs/WaltzInBMinor.mid
  Songs/TurkishMarch.mid Songs/RaindropPrelude.mid Songs/PathetiqueAdagio.mid Songs/DebussyArabesque.mid
  Songs/MapleLeafRag.mid Songs/ClairDeLune.mid Songs/PathetiqueRondo.mid Songs/ImpromptuInEFlat.mid
  Songs/EtudeOp25No2.mid Songs/EtudeOp25No1.mid Songs/EtudeOp10No9.mid Songs/FantaisieImpromptu.mid
  Songs/RevolutionaryEtude.mid Songs/BlackKeyEtude.mid Songs/AppassionataFinale.mid Songs/EtudeOp10No2.mid
  Songs/EtudeOp10No1.mid Songs/Ballade4.mid
  Fonts/Bravura.otf)       # the symbols of sheet music
# Recordings for the built-in pianos, every third key at three loudnesses: made by Piano/convert.cpp
foreach(note RANGE 21 108 3)
  string(LENGTH ${note} digits)
  if(digits LESS 3)
    set(note 0${note})
  endif()
  list(APPEND recordings Piano/n${note}_0.ogg Piano/n${note}_1.ogg Piano/n${note}_2.ogg)
endforeach()
juce_add_binary_data(PianoData NAMESPACE PianoData HEADER_NAME PianoData.h SOURCES ${recordings})
target_sources(TeachMePiano PRIVATE Source/Main.cpp)
target_compile_definitions(TeachMePiano PRIVATE
  $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>
  JUCE_PLUGINHOST_VST3=1
  $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0)
# Given by .github/workflows/publish.yml, for the version and the Check for new version button in About
set(TEACHMEPIANO_ITCH_PAGE "" CACHE STRING "The page on itch.io, as name/project")
set(TEACHMEPIANO_VERSION "" CACHE STRING "The version that is published, such as 0.1.0.3")
if(TEACHMEPIANO_ITCH_PAGE AND TEACHMEPIANO_VERSION)
  target_compile_definitions(TeachMePiano PRIVATE
    TEACHMEPIANO_ITCH_PAGE="${TEACHMEPIANO_ITCH_PAGE}"
    TEACHMEPIANO_VERSION="${TEACHMEPIANO_VERSION}")
endif()
target_link_libraries(TeachMePiano PRIVATE
  Songs
  PianoData
  juce::juce_audio_utils
  juce::juce_audio_processors
  PUBLIC juce::juce_recommended_config_flags)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
