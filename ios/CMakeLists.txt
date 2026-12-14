cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0")
project(DragonflyIOS VERSION 3.2.10)
set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.6
  GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

file(GLOB COMMON_SRC CONFIGURE_DEPENDS
  ${ROOT}/common/*.cpp ${ROOT}/common/freeverb/*.cpp)

function(add_dragonfly NAME DIR CODE)
  file(GLOB DSP_SRC CONFIGURE_DEPENDS ${ROOT}/plugins/${DIR}/*.cpp)
  list(FILTER DSP_SRC EXCLUDE REGEX "(Plugin|UI|Artwork|Widget|Window|Main)[^/]*$")

  juce_add_plugin(Dragonfly${NAME}
    PRODUCT_NAME "Dragonfly ${NAME}"
    COMPANY_NAME "Michael Willis"
    BUNDLE_ID com.michaelwillis.dragonfly.${NAME}
    FORMATS Standalone AUv3
    PLUGIN_MANUFACTURER_CODE Mwlb
    PLUGIN_CODE ${CODE}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect)

  target_sources(Dragonfly${NAME} PRIVATE
    ${ROOT}/ios/Source/Wrapper.cpp ${DSP_SRC} ${COMMON_SRC})

  target_include_directories(Dragonfly${NAME} PRIVATE
    ${ROOT}/plugins/${DIR} ${ROOT}/common ${ROOT}/common/freeverb
    ${ROOT}/dpf ${ROOT}/dpf/distrho)

  target_compile_definitions(Dragonfly${NAME} PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)

  target_link_libraries(Dragonfly${NAME} PRIVATE
    juce::juce_audio_utils
    juce::juce_recommended_config_flags)
endfunction()

add_dragonfly(HallReverb       dragonfly-hall-reverb       Dfhl)
add_dragonfly(RoomReverb       dragonfly-room-reverb       Dfrm)
add_dragonfly(PlateReverb      dragonfly-plate-reverb      Dfpl)
add_dragonfly(EarlyReflections dragonfly-early-reflections Dfer)
