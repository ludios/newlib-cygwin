#include <windows.h>
#include <stdio.h>
#include <cygwin/cygwin_dll.h>
int x = 5;
static void __attribute__ ((destructor)) d (void) { printf ("detach0.dll: destructor\n"); }
BOOL APIENTRY DllMain (HINSTANCE h, DWORD reason, LPVOID r) { return reason == DLL_PROCESS_ATTACH; }
