# Toolchain: clang targeting ARM64 Linux (docs/arm64-linux-round.md, wave A0,
# unit A0-b). The model is cmake/x86_64-linux.cmake.
#
# The fourth build, the --preset linux-aarch64: the same ELF as the
# linux-x86_64 preset's (the based image; CMakeLists.txt reads the width from
# CMAKE_SIZEOF_VOID_P, 8 here), for an ARM64 processor (the owner's Raspberry
# Pi 4). What the target asks of a compile and a link - __cdecl empty (one
# calling rule on ARM64, no ms_abi), PIE - is cmake/linux_target.cmake's,
# which reads CMAKE_SYSTEM_PROCESSOR; this file names the compiler and the
# system only.
#
# Two ways to use it (the owner's call 1 of the round doc, section 6: a cross
# build for the loop, one native build on the Pi before the proof):
#
#   * Native, on an ARM64 Linux machine with clang (the Pi): nothing to set.
#     The system's own headers and libraries are the sysroot, and the
#     system's linker links.
#   * Cross, on any other host (Windows with the clang of the llvm-mingw
#     toolchain, or an x86-64 Linux such as the WSL): set BOF3X_LINUX_SYSROOT
#     to an ARM64 Linux root that holds libstdc++'s headers and glibc's link
#     files as plain files. cmake/linux_sysroot.sh makes one: run it on the
#     ARM64 machine (bash cmake/linux_sysroot.sh ~/bof3x-sysroot) and copy the
#     folder over. The link is then ld.lld's. Nothing built this way runs on
#     the host: it is a build to copy to the ARM64 machine.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(_triple aarch64-linux-gnu)
set(CMAKE_C_COMPILER   clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET   ${_triple})
set(CMAKE_CXX_COMPILER_TARGET ${_triple})

if(DEFINED ENV{BOF3X_LINUX_SYSROOT} AND NOT "$ENV{BOF3X_LINUX_SYSROOT}" STREQUAL "")
  file(TO_CMAKE_PATH "$ENV{BOF3X_LINUX_SYSROOT}" CMAKE_SYSROOT)
endif()
# Native: a Linux host whose own processor is ARM64 (uname -m: aarch64).
# Anything else is a cross build, and the host's own root holds no ARM64
# libraries to link against.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
  set(_bof3x_cross OFF)
else()
  set(_bof3x_cross ON)
endif()
if(_bof3x_cross)
  if(NOT CMAKE_SYSROOT)
    message(FATAL_ERROR
      "cmake/aarch64-linux.cmake on a ${CMAKE_HOST_SYSTEM_NAME} ${CMAKE_HOST_SYSTEM_PROCESSOR} host is a cross build "
      "and needs BOF3X_LINUX_SYSROOT: an ARM64 Linux root with libstdc++'s headers and glibc's link files as plain "
      "files. Make one on the ARM64 machine with bash cmake/linux_sysroot.sh <folder>, copy the folder here, then set "
      "BOF3X_LINUX_SYSROOT=<folder>.")
  endif()
  if(EXISTS "${CMAKE_SYSROOT}/usr/lib/${_triple}/crt1.o")
    set(_sysroot_libdir "${CMAKE_SYSROOT}/usr/lib/${_triple}")
  elseif(EXISTS "${CMAKE_SYSROOT}/usr/lib/crt1.o")
    set(_sysroot_libdir "${CMAKE_SYSROOT}/usr/lib")
  elseif(EXISTS "${CMAKE_SYSROOT}/usr/lib64/crt1.o")
    set(_sysroot_libdir "${CMAKE_SYSROOT}/usr/lib64")
  else()
    message(FATAL_ERROR "BOF3X_LINUX_SYSROOT=${CMAKE_SYSROOT} holds no usr/lib/${_triple}/crt1.o, "
      "usr/lib/crt1.o or usr/lib64/crt1.o: not an ARM64 sysroot cmake/linux_sysroot.sh made")
  endif()
  # The host's own linker cannot write an ARM64 ELF: the toolchain's ld.lld
  # does (llvm-mingw has one; on a Linux host, the lld package).
  set(CMAKE_EXE_LINKER_FLAGS_INIT    "-fuse-ld=lld")
  set(CMAKE_SHARED_LINKER_FLAGS_INIT "-fuse-ld=lld")
  set(CMAKE_MODULE_LINKER_FLAGS_INIT "-fuse-ld=lld")
  # The host's pkg-config, if any, reads the host's own libraries: it may find
  # nothing of them (SDL3 probes for dbus, X11 and others through it).
  set(ENV{PKG_CONFIG_LIBDIR} "${_sysroot_libdir}/pkgconfig")
  set(ENV{PKG_CONFIG_SYSROOT_DIR} "${CMAKE_SYSROOT}")
endif()

if(CMAKE_SYSROOT)
  set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}")
  set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
  set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
  set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
  set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
endif()
