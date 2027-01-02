/* load.c: Windows programs that load cygwin1.dll themselves  */

#include "test.h"

#ifdef __CYGWIN__

FIX (signals, 5, "such a program can use the functions for signals")
{
  char path[PATH_MAX] = "";
  CHECK (readlink ("/proc/self/exe", path, sizeof path - 1) > 0);
  strcpy (strrchr (path, '/'), "/windows/load.exe");
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      execl (path, "load", NULL);
      _exit (1);
    }
  CHECK (succeeds (pid));
}

#endif
