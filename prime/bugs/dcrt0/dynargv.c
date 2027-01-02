/* A Windows program that loads cygwin1.dll with LoadLibrary() and calls
   cygwin_dll_init(): __argv and program_invocation_name point to a part of the
   stack that is free again. */
#include "native.h"

static __attribute__ ((noinline)) void
use_stack (void)
{
  volatile char buf[100000];

  for (int i = 0; i < sizeof buf; i++)
    buf[i] = 'X';
  __asm__ volatile ("" : : "r" (buf) : "memory");
}

static void
work (void)
{
  char self[MAX_PATH], line[] = "dynargv a b";
  STARTUPINFOA si = { .cb = sizeof si };
  PROCESS_INFORMATION pi;

  if (GetEnvironmentVariableA ("LAUNCHED", NULL, 0))
    {
      load_cygwin ();
      use_stack ();
      char *name = *(char **) GetProcAddress (cygwin, "program_invocation_name");
      name[10] = '\0';
      print ("%s: program_invocation_name is \"%s\", expected \"dynargv\"\n",
	     lstrcmpA (name, "dynargv") ? "BUG" : "ok", name);
      return;
    }
  SetEnvironmentVariableA ("LAUNCHED", "1");
  GetModuleFileNameA (NULL, self, sizeof self);
  CreateProcessA (self, line, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
  WaitForSingleObject (pi.hProcess, 10000);
}
