/* load.c: a Windows program that loads cygwin1.dll itself

   It has no C library, because Cygwin's would already load the DLL.
   ../load.c starts it.  */

#include <windows.h>

/* Return whether the functions for signals work. */
static int __attribute__ ((noinline))
use_cygwin (void)
{
  HMODULE dll = LoadLibraryA ("cygwin1.dll");
  void (*init) (void) = (void *) GetProcAddress (dll, "cygwin_dll_init");
  int (*sigpending) (void *) = (void *) GetProcAddress (dll, "sigpending");
  int (*raise) (int) = (void *) GetProcAddress (dll, "raise");
  long long pending;

  init ();
  return raise (0) == 0 && sigpending (&pending) == 0 && pending == 0;
}

void
start (void)
{
  /* cygwin_dll_init() overwrites the oldest part of the stack, see the comment
     before it. */
  volatile char unused[20000];

  unused[0] = 0;
  ExitProcess (use_cygwin () ? 0 : 1);
}
