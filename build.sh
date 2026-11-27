#!/bin/sh
# Cross-compile from Linux with MinGW-w64 (apt install g++-mingw-w64-x86-64)
x86_64-w64-mingw32-windres src/wintux.rc -O coff -o src/res.o
x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -municode -mwindows -static -o Wintux.exe src/wintux.cpp src/res.o \
  -lgdiplus -lole32 -lshell32 -luuid -ldwmapi -lpowrprof -luser32 -lgdi32 -ladvapi32 -lcomdlg32 -lwinmm -lpsapi -liphlpapi -lwlanapi
