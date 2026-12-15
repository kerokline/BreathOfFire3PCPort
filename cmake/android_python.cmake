# The importer's interpreter for the game's APK (docs/android-install-round.md,
# wave I1, unit I1-i): libbof3x_python.so, the JNI start of python.org's
# CPython that org.bof3x.app.Bof3xSetup's setup process loads
# (android/native/bof3x_python.cpp). cmake/android_target.cmake includes this
# for BOF3X_ANDROID_MAIN=game alone; the game's libmain.so does not link it.
#
# BOF3X_ANDROID_PYTHON is the folder tools/android_payload.py writes
# (android/app/build.gradle passes build-android/python): the package of this
# ABI is unpacked in <it>/<ANDROID_ABI>/prefix, its headers and
# libpython3.14.so. The library is linked against libpython by name (-l), so
# the APK's lib/<abi>/ does not get a copy of it: libpython3.14.so travels in
# the payload's <abi>.zip (an asset, packed) and the setup process loads it
# from the app's files folder before this library.

if(NOT BOF3X_ANDROID_PYTHON)
  message(FATAL_ERROR "The game's APK carries the importer's interpreter: BOF3X_ANDROID_PYTHON names the folder "
    "tools/android_payload.py writes (android/app/build.gradle passes it)")
endif()
set(BOF3X_ANDROID_PYTHON_XY "3.14")
set(_bof3x_py_prefix "${BOF3X_ANDROID_PYTHON}/${ANDROID_ABI}/prefix")
set(_bof3x_py_include "${_bof3x_py_prefix}/include/python${BOF3X_ANDROID_PYTHON_XY}")
set(_bof3x_py_lib "${_bof3x_py_prefix}/lib")
if(NOT EXISTS "${_bof3x_py_include}/Python.h" OR NOT EXISTS "${_bof3x_py_lib}/libpython${BOF3X_ANDROID_PYTHON_XY}.so")
  message(FATAL_ERROR "${_bof3x_py_prefix} has no Python.h or libpython${BOF3X_ANDROID_PYTHON_XY}.so: "
    "run tools/android_payload.py --out ${BOF3X_ANDROID_PYTHON}")
endif()

add_library(bof3x_python SHARED "${CMAKE_CURRENT_LIST_DIR}/../android/native/bof3x_python.cpp")
target_include_directories(bof3x_python PRIVATE "${_bof3x_py_include}")
target_compile_options(bof3x_python PRIVATE -Wall -Wextra -Werror=return-type -Wno-deprecated-declarations -fno-exceptions -fno-rtti
                       -Wno-missing-field-initializers)
set_target_properties(bof3x_python PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_link_options(bof3x_python PRIVATE "-L${_bof3x_py_lib}" -Wl,--no-undefined)
target_link_libraries(bof3x_python PRIVATE "python${BOF3X_ANDROID_PYTHON_XY}" log)
message(STATUS "bof3x Android: libbof3x_python.so against CPython at ${_bof3x_py_prefix}")
