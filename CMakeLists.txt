cmake_minimum_required(VERSION 3.24)
project(PaxImperia LANGUAGES C CXX OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0)
endif()

find_package(SDL3 REQUIRED CONFIG)

add_executable(PaxImperia MACOSX_BUNDLE
  src/main.mm
  src/core/Assets.cpp
  src/res/ResFile.cpp
  src/res/Strings.cpp
  src/gfx/Image.cpp
  src/gfx/Font.cpp
  src/gfx/Screen.cpp
  src/ui/View.cpp
  src/ui/MainMenu.cpp
  src/ui/AssetBrowser.cpp
  src/ui/ViewScreen.cpp
  src/ui/SpeciesScreen.cpp
  src/ui/GameSetupScreen.cpp
  src/ui/DesignerScreen.cpp
  src/core/Settings.cpp
  src/game/SpeciesDesign.cpp
  src/game/Universe.cpp
  src/game/Game.cpp
  src/ui/GalaxyMap.cpp
  src/ui/BridgeScreen.cpp
  src/ui/SectorInfoPanel.cpp
  src/ui/SectorScreen.cpp
  src/media/Movie.mm
  src/media/Music.mm
  src/media/Sound.cpp
)
target_include_directories(PaxImperia PRIVATE src)
target_compile_options(PaxImperia PRIVATE -Wall -Wextra -Wno-unused-parameter
  $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
target_link_libraries(PaxImperia PRIVATE SDL3::SDL3
  "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo"
  "-framework QuartzCore" "-framework Foundation")
set_target_properties(PaxImperia PROPERTIES
  OUTPUT_NAME "Pax Imperia"
  MACOSX_BUNDLE_BUNDLE_NAME "Pax Imperia"
  MACOSX_BUNDLE_GUI_IDENTIFIER "com.whitetalon.paximperia"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1.0")
