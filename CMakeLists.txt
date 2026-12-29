cmake_minimum_required(VERSION 3.22)
project(reed_organ LANGUAGES C CXX)   # C (and OBJC/OBJCXX on macOS) for the plugin build
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

# The reeds run four at a time (src/reed/F4.h); the browser needs this for it.
set(SYNTHKIT_WASM_SIMD ON)
add_subdirectory(synthkit)
include(CTest)

synthkit_add_synth(reed_organ SOURCES src/Synth.cpp)

# The reed lab: benchmarks, the solver's check, every reed's speech, the tuning table.
if(NOT CMAKE_CROSSCOMPILING AND NOT SYNTHKIT_PLUGIN AND NOT CMAKE_SYSTEM_NAME STREQUAL "WASI")
  find_package(Threads REQUIRED)
  add_executable(reed_lab tools/lab/lab.cpp)
  target_compile_features(reed_lab PRIVATE cxx_std_20)
  target_link_libraries(reed_lab PRIVATE Threads::Threads)
  add_test(NAME reed_lab COMMAND reed_lab)
endif()
