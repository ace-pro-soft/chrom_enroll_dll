cmake_minimum_required(VERSION 3.15)

# Honor CMAKE_MSVC_RUNTIME_LIBRARY (static CRT on Windows -> no VC++ redist).
if(POLICY CMP0091)
  cmake_policy(SET CMP0091 NEW)
endif()

project(che LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)       # export only what che.h marks
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# --- the shared library -------------------------------------------------
# All three backends are listed unconditionally; each guards its own body
# with #ifdef, so the non-matching ones compile to empty translation units.
add_library(che SHARED
  src/che.cpp
  src/backend_windows.cpp
  src/backend_linux.cpp
  src/backend_macos.cpp
)

target_include_directories(che PUBLIC include)
target_compile_definitions(che PRIVATE CHE_BUILD)
set_target_properties(che PROPERTIES OUTPUT_NAME che)

#   Windows -> che.dll (+ che.lib)   Linux -> libche.so   macOS -> libche.dylib
if(WIN32)
  target_link_libraries(che PRIVATE advapi32)
  set_property(TARGET che PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
elseif(APPLE)
  target_link_libraries(che PRIVATE "-framework CoreFoundation")
endif()

# --- optional: a tiny host that links the library and calls Activate ----
option(CHE_BUILD_SELFTEST "Build the selftest host" ON)
if(CHE_BUILD_SELFTEST)
  add_executable(che-selftest examples/selftest.c)
  target_include_directories(che-selftest PRIVATE include)
  target_link_libraries(che-selftest PRIVATE che)
endif()
