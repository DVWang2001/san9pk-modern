@echo off
rem Needs a 32-bit MinGW gcc (e.g. C:\MinGW\bin\gcc.exe, 6.3.0). The game is 32-bit.
rem MinGW 6.3 has no d3d11.h: it is taken from a mingw-w64 install (here Strawberry Perl). Keep -idirafter; -I breaks stdio.
C:\MinGW\bin\gcc -shared -O2 -static-libgcc -s -D__C89_NAMELESS=__extension__ -o MyDoc.dll src\patch.c src\mydoc.def -idirafter C:/Strawberry/c/x86_64-w64-mingw32/include -Wl,--enable-stdcall-fixup -lgdi32 -luser32 -lwinmm
