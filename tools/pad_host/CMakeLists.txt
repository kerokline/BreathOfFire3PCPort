# Test of the pads read as one (src/input/pad_sdl.cpp, DIV-0050) over SDL's
# virtual joysticks: no pad, no window, no game data. It links the SDL the
# game's build made.
#   cmake -S tools/pad_host -B <scratch>/pad-host -DSDL_SRC=<build>/_deps/sdl3-src -DSDL_LIB=<the build's SDL3 library>
#   cmake --build <scratch>/pad-host && <scratch>/pad-host/pad_tests
cmake_minimum_required(VERSION 3.20)
project(bof3x_pad_host CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(REPO_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
set(SDL_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../build/_deps/sdl3-src CACHE PATH "SDL3's source tree (the build's FetchContent copy)")
set(SDL_LIB "" CACHE FILEPATH "The SDL3 library of the game's build: libSDL3.so.0, or the static libSDL3.a on Windows")
if(NOT EXISTS "${SDL_LIB}")
  message(FATAL_ERROR "SDL_LIB=${SDL_LIB} is no file: build the game first and name its SDL3 library")
endif()
add_executable(pad_tests pad_tests.cpp ${REPO_SRC}/input/pad_sdl.cpp ${REPO_SRC}/input/bindings.cpp)
target_include_directories(pad_tests PRIVATE ${REPO_SRC} ${SDL_SRC}/include)
target_compile_options(pad_tests PRIVATE -Wall -Wextra)
target_link_libraries(pad_tests PRIVATE ${SDL_LIB})
if(WIN32)
  target_link_options(pad_tests PRIVATE -static)
  target_link_libraries(pad_tests PRIVATE setupapi winmm imm32 ole32 oleaut32 version uuid gdi32 user32 advapi32 shell32
                        cfgmgr32 hid)
endif()
