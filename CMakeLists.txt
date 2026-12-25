cmake_minimum_required(VERSION 3.22)
project(RetroVox VERSION 1.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Link the MSVC runtime statically so the plugin needs no redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(flite_lts STATIC third_party/flite_lts/cmu_lts_model.c third_party/flite_lts/cmu_lts_rules.c)
target_include_directories(flite_lts PRIVATE third_party/flite_lts/shim third_party/flite_lts)

# The engine must stay free of plugin-framework code.
add_library(retrovox_engine STATIC engine/phonemes.cpp engine/lexicon.cpp engine/score.cpp engine/voice.cpp engine/synth.cpp engine/player.cpp engine/audition.cpp)
target_include_directories(retrovox_engine PUBLIC engine)
target_link_libraries(retrovox_engine PRIVATE flite_lts)
if(MSVC)
  target_compile_options(retrovox_engine PRIVATE /W4)
else()
  target_compile_options(retrovox_engine PRIVATE -Wall -Wextra)
endif()

add_executable(retrovox-cli cli/main.cpp)
target_link_libraries(retrovox-cli PRIVATE retrovox_engine)
target_compile_definitions(retrovox-cli PRIVATE RV_DICT_PATH="${CMAKE_SOURCE_DIR}/data/cmudict.dict")

include(CTest)
if(BUILD_TESTING AND EXISTS "${CMAKE_SOURCE_DIR}/tests/tests.cpp")
  add_executable(retrovox-tests tests/tests.cpp)
  target_link_libraries(retrovox-tests PRIVATE retrovox_engine)
  target_compile_definitions(retrovox-tests PRIVATE RV_DICT_PATH="${CMAKE_SOURCE_DIR}/data/cmudict.dict")
  foreach(group lexicon syllables timing pitch phonemes ringing stream realtime audition controls determinism looping robustness)
    add_test(NAME ${group} COMMAND retrovox-tests ${group})
  endforeach()
endif()

option(RETROVOX_PLUGIN "Build the VST3 and standalone plugin" OFF)
if(RETROVOX_PLUGIN)
  add_subdirectory(plugin)
endif()
