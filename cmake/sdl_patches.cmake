# Our changes to the SDL tree FetchContent took (cmake/patches/sdl-*.patch),
# applied once, at configure time: a tree that has a patch already is left as
# it is, and a patch that does not fit stops the configure (the pinned tag
# moved: make the patch again, or drop it if SDL has the change).
# Each patch is against SDL3_SOURCE_DIR and says itself what it is for.
find_package(Git REQUIRED)

function(bof3x_patch_sdl name marker file)
  set(_patch "${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/${name}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_patch}")
  file(SHA256 "${_patch}" _hash)
  set(_stamp "${SDL3_BINARY_DIR}/${name}.applied")
  file(STRINGS "${SDL3_SOURCE_DIR}/${file}" _has REGEX "${marker}" LIMIT_COUNT 1)
  if(_has)
    set(_was "")
    if(EXISTS "${_stamp}")
      file(READ "${_stamp}" _was)
    endif()
    if(_was STREQUAL _hash)
      return()
    endif()
    # Patched by another text of the patch, or by a build folder since
    # removed: back to SDL's own file first.
    execute_process(COMMAND "${GIT_EXECUTABLE}" checkout -- "${file}"
      WORKING_DIRECTORY "${SDL3_SOURCE_DIR}" RESULT_VARIABLE _rc ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
      message(FATAL_ERROR "SDL's ${file} could not be put back before ${name}: ${_err}")
    endif()
  endif()
  # --ignore-whitespace: SDL's tree has CRLF line ends where git's autocrlf is on.
  execute_process(COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace --whitespace=nowarn "${_patch}"
    WORKING_DIRECTORY "${SDL3_SOURCE_DIR}" RESULT_VARIABLE _rc ERROR_VARIABLE _err)
  # git apply says nothing and changes nothing for a path outside its
  # repository, so the file is read again and not the exit code alone.
  file(STRINGS "${SDL3_SOURCE_DIR}/${file}" _has REGEX "${marker}" LIMIT_COUNT 1)
  if(NOT _rc EQUAL 0 OR NOT _has)
    message(FATAL_ERROR "${name} does not apply to SDL's ${file}: ${_err}")
  endif()
  file(WRITE "${_stamp}" "${_hash}")
  message(STATUS "SDL patched: ${name}")
endfunction()

# SDL's Direct3D 12 GPU driver, which only the Windows builds compile.
if(WIN32 AND BOF3X_SDLGPU)
  bof3x_patch_sdl(sdl-d3d12-texture-heaps.patch "D3D12_TEXTURE_HEAP_SLOTS" src/gpu/d3d12/SDL_gpu_d3d12.c)
endif()
