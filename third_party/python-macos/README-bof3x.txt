The license texts of the Python inside bof3x.app (the macOS download).

These files are the notices alone: no code of these projects is in this
repository. tools/release_macos.py fetches the Python build, pinned by its
sha256, and puts these texts in the download's licenses/python/ folder.

Source: python-build-standalone release 20261020, the archive
cpython-3.13.16+20261020-aarch64-apple-darwin-pgo+lto-full.tar.zst, folder
python/licenses/. The build links each of these into the python3 program.

  cpython.txt     CPython 3.13.16, and the software that CPython holds
  hacl-star.txt   HACL*, the hash modules (head of CPython 3.13.16's
                  Modules/_hacl/Hacl_Hash_SHA2.c)
  bzip2.txt       _bz2
  expat.txt       pyexpat
  libffi.txt      _ctypes
  liblzma.txt     _lzma
  libuuid.txt     _uuid
  mpdecimal.txt   _decimal
  openssl-3.txt   _ssl and _hashlib
  sqlite.txt      _sqlite3

zlib, ncurses and libedit are macOS's own libraries and are not carried. Tcl
and Tk are in the build and are left out of the app.
