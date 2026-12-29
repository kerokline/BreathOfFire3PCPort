#!/bin/bash
# linux_sysroot.sh DEST - copy what the linux-x86_64 or linux-aarch64 preset
# needs from this Linux system into DEST, a sysroot a clang on another host
# can read. The processor is this system's own (uname -m: x86_64 or aarch64).
#
# Why: the preset's cross build on Windows (cmake/x86_64-linux.cmake) can
# compile against the WSL's root through //wsl.localhost/<distribution>, but
# it cannot link there: Windows does not follow the WSL's symbolic links
# (/lib64, libstdc++.so, libmvec.so and others read as I/O errors), and
# libc.so's linker script names /lib64/ld-linux-x86-64.so.2. This script runs
# on the Linux side (in the WSL: wsl -e bash cmake/linux_sysroot.sh
# /mnt/c/...) and copies the headers and the link files with every link
# followed, so DEST holds plain files only.
#
# The ARM64 cross build (cmake/aarch64-linux.cmake; docs/arm64-linux-round.md,
# A0-b) takes a sysroot made the same way on an ARM64 machine (the Pi:
# bash cmake/linux_sysroot.sh ~/bof3x-sysroot-aarch64), copied to the host
# that cross-compiles. Install there first what the build compiles against:
# g++ (libstdc++), and SDL3's desktop headers if the build is to open a window
# (the X11 and Wayland development packages); /usr/include is copied whole.
#
# What it copies: /usr/include; the gcc folder clang's driver reads
# (crtbegin.o, libgcc, libstdc++); glibc's start files and libraries; the
# dynamic loader where libc.so's linker script names it. No game data, nothing
# of this repository. DEST is a build input like a build folder: keep it out
# of the repository (C:/Users/<you>/bof3x-runs/linux-sysroot, say).
#
# On a Linux machine of the target's processor the preset needs none of this:
# it builds against /.
set -euo pipefail
if [ $# -ne 1 ]; then
  echo "usage: linux_sysroot.sh DEST" >&2
  exit 2
fi
dest=$1
case "$(uname -m)" in
  x86_64)  multi=x86_64-linux-gnu;  gcc_triples="x86_64-linux-gnu x86_64-pc-linux-gnu x86_64-redhat-linux" ;;
  aarch64) multi=aarch64-linux-gnu; gcc_triples="aarch64-linux-gnu aarch64-unknown-linux-gnu aarch64-pc-linux-gnu aarch64-redhat-linux" ;;
  *) echo "linux_sysroot: uname -m is $(uname -m): no preset builds for it (x86_64, aarch64)" >&2; exit 1 ;;
esac
gcc_dir=""
for t in $gcc_triples; do
  cand=$(ls -d /usr/lib/gcc/$t/* 2>/dev/null | sort -V | tail -n 1 || true)
  if [ -n "$cand" ]; then
    gcc_dir=$cand
    break
  fi
done
if [ -z "$gcc_dir" ]; then
  echo "linux_sysroot: no /usr/lib/gcc/$multi/<version> (or *-pc-linux-gnu): install g++ (libstdc++'s headers and libraries)" >&2
  exit 1
fi
if [ -e "/usr/lib/$multi/crt1.o" ]; then
  libdir="/usr/lib/$multi"
elif [ -e "/usr/lib/crt1.o" ]; then
  libdir="/usr/lib"
elif [ -e "/usr/lib64/crt1.o" ]; then
  libdir="/usr/lib64"
else
  echo "linux_sysroot: no crt1.o under /usr/lib/$multi, /usr/lib or /usr/lib64" >&2
  exit 1
fi
mkdir -p "$dest/usr" "$dest$libdir" "$(dirname "$dest$gcc_dir")"
echo "linux_sysroot: /usr/include"
rm -rf "$dest/usr/include"
# On a Windows disk (/mnt/c) names are not case-sensitive, and a few of the
# kernel's netfilter headers differ in case alone (xt_CONNMARK.h and
# xt_connmark.h): tar writes the second of each pair over the first, where cp
# would fail. No source here includes them. -h follows the links.
tar -C /usr -chf - include | tar -C "$dest/usr" -xf -
echo "linux_sysroot: $gcc_dir"
rm -rf "$dest$gcc_dir"
cp -rL "$gcc_dir" "$dest$gcc_dir"
echo "linux_sysroot: $libdir (start files and glibc)"
for f in crt1.o crti.o crtn.o Scrt1.o rcrt1.o \
         libc.so libc.so.6 libc_nonshared.a ld-linux-x86-64.so.2 ld-linux-aarch64.so.1 \
         libm.so libm.so.6 libmvec.so libmvec.so.1 \
         libdl.so.2 libdl.a libpthread.so.0 libpthread.a librt.so.1 librt.a \
         libgcc_s.so.1 libstdc++.so.6; do
  if [ -e "$libdir/$f" ]; then
    cp -L "$libdir/$f" "$dest$libdir/$f"
  fi
done
# What glibc's linker scripts name by an absolute path (libc.so: the loader,
# /lib64/ld-linux-x86-64.so.2 on x86-64, /lib/ld-linux-aarch64.so.1 on ARM64;
# libm.so: libmvec): a linker reading a script inside the sysroot looks for
# each under DEST, so each is copied to its own path there.
for script in libc.so libm.so; do
  s=$libdir/$script
  [ -f "$s" ] || continue
  [ "$(head -c 4 "$s" | od -An -c | tr -d ' ')" = '177ELF' ] && continue   # a library, not a script
  for p in $(grep -oE '/(usr/)?lib(64)?/[^ )]+' "$s"); do
    if [ ! -e "$dest$p" ]; then
      mkdir -p "$(dirname "$dest$p")"
      cp -L "$p" "$dest$p"
    fi
  done
done
# What SDL3, fetched and built at configure time, compiles its optional
# backends against: the pkg-config files (the toolchain files point
# PKG_CONFIG_LIBDIR at DEST's copy), the development links (lib<name>.so,
# installed by the -dev packages) whose sonames SDL3 reads for its dynamic
# loading, and the processor's own include folders under $libdir
# that pkg-config's Cflags name by ${libdir} - dbus-1.0/include
# (dbus-arch-deps.h) and glib-2.0/include (glibconfig.h), which SDL3's dbus
# and ibus code includes. Without the last, a cross build's SDL3 stops on
# them (A1-h, 2026-12-06: 44 objects). Each is what the -dev packages
# installed here; nothing else is added.
echo "linux_sysroot: $libdir (pkg-config, development links, include folders)"
if [ -d "$libdir/pkgconfig" ]; then
  rm -rf "$dest$libdir/pkgconfig"
  cp -rL "$libdir/pkgconfig" "$dest$libdir/pkgconfig"
fi
for so in "$libdir"/*.so; do
  # A development link alone: lib<name>.so a link to lib<name>.so.<version>.
  # Drivers and plugins that are named .so as files (Mesa's, Vulkan's) are not.
  [ -L "$so" ] && [ -e "$so" ] || continue
  case "$(basename "$(readlink "$so")")" in "$(basename "$so")".*) ;; *) continue ;; esac
  [ -e "$dest$so" ] || cp -L "$so" "$dest$so"
done
for inc in "$libdir"/*/include; do
  [ -d "$inc" ] || continue
  rm -rf "$dest$inc"
  mkdir -p "$(dirname "$dest$inc")"
  cp -rL "$inc" "$dest$inc"
done
echo "linux_sysroot: done: $dest ($(du -sh "$dest" | cut -f1))"
