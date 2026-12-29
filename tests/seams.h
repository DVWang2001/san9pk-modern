// Windows calls of patch.c that a test wants to control are routed to t_* functions; everything else stays real.
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <setjmp.h>
#define DllMain patch_DllMain
