/* After dlopen() and dlclose() of a Windows DLL, fork() crashes the process. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      void *h = dlopen ("/cygdrive/c/Windows/System32/version.dll", RTLD_LAZY);
      if (!h || dlclose (h)) _exit (2);
      pid_t child = fork ();
      if (child == 0) _exit (0);
      _exit (child > 0 ? 42 : 3);
    }
  int status;
  waitpid (pid, &status, 0);
  printf ("%s: dlopen(), dlclose(), fork(): wait status %#x, expected 0x2a00\n", status == 0x2a00 ? "ok" : "BUG", status);
}
