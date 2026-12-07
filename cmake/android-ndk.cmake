# The Android presets' toolchain (CMakePresets.json: android-arm64-v8a,
# android-x86_64; docs/android-round.md, unit N0-b). It finds the NDK the
# Gradle build names and hands over to the NDK's own toolchain file, with the
# settings Gradle's externalNativeBuild passes (android/app/build.gradle):
# the least API, the static C++ library SDL's project asks for. The preset
# gives ANDROID_ABI. What it builds is cmake/android_target.cmake.
#
# The NDK's version and the least API have one source, android/gradle.properties
# (bof3x.ndkVersion, bof3x.minSdk), which Gradle reads too.
# The NDK: ANDROID_NDK_ROOT if set, else <SDK>/ndk/<bof3x.ndkVersion> with
# the SDK from ANDROID_HOME or ANDROID_SDK_ROOT.

set(_bof3x_props "${CMAKE_CURRENT_LIST_DIR}/../android/gradle.properties")
foreach(_key ndkVersion minSdk)
  file(STRINGS "${_bof3x_props}" _line REGEX "^bof3x\\.${_key}=")
  if(NOT _line)
    message(FATAL_ERROR "cmake/android-ndk.cmake: ${_bof3x_props} has no bof3x.${_key}= line")
  endif()
  string(REGEX REPLACE "^bof3x\\.${_key}=" "" _bof3x_${_key} "${_line}")
endforeach()

if(DEFINED ENV{ANDROID_NDK_ROOT} AND NOT "$ENV{ANDROID_NDK_ROOT}" STREQUAL "")
  file(TO_CMAKE_PATH "$ENV{ANDROID_NDK_ROOT}" _bof3x_ndk)
else()
  set(_bof3x_sdk "$ENV{ANDROID_HOME}")
  if(_bof3x_sdk STREQUAL "")
    set(_bof3x_sdk "$ENV{ANDROID_SDK_ROOT}")
  endif()
  if(_bof3x_sdk STREQUAL "")
    message(FATAL_ERROR "cmake/android-ndk.cmake: set ANDROID_HOME (the Android SDK) or ANDROID_NDK_ROOT (the NDK)")
  endif()
  file(TO_CMAKE_PATH "${_bof3x_sdk}/ndk/${_bof3x_ndkVersion}" _bof3x_ndk)
endif()
if(NOT EXISTS "${_bof3x_ndk}/build/cmake/android.toolchain.cmake")
  message(FATAL_ERROR "cmake/android-ndk.cmake: no NDK at ${_bof3x_ndk} (android/gradle.properties names ${_bof3x_ndkVersion})")
endif()
file(STRINGS "${_bof3x_ndk}/source.properties" _bof3x_rev REGEX "^Pkg\\.Revision *= *")
string(REGEX REPLACE "^Pkg\\.Revision *= *" "" _bof3x_rev "${_bof3x_rev}")
if(NOT _bof3x_rev STREQUAL _bof3x_ndkVersion)
  message(FATAL_ERROR "cmake/android-ndk.cmake: the NDK at ${_bof3x_ndk} is ${_bof3x_rev}; android/gradle.properties names ${_bof3x_ndkVersion}")
endif()

if(NOT ANDROID_ABI)
  message(FATAL_ERROR "cmake/android-ndk.cmake: ANDROID_ABI is not set (the presets set arm64-v8a or x86_64)")
endif()
set(ANDROID_PLATFORM "android-${_bof3x_minSdk}" CACHE STRING "The least Android API (android/gradle.properties)")
set(ANDROID_STL "c++_static" CACHE STRING "The C++ library, as SDL's android-project has it")
include("${_bof3x_ndk}/build/cmake/android.toolchain.cmake")
