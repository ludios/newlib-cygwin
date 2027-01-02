/* After dlopen() and dlclose() of a Windows DLL that isn't a Cygwin DLL, the
   next fork() crashes the calling process. */
#include "dlltest.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      void *dll = dlopen ("/cygdrive/c/Windows/System32/version.dll", RTLD_NOW);
      if (!dll || dlclose (dll)) _exit (1);
      pid_t child = fork ();
      if (child == 0) _exit (0);
      _exit (child > 0 ? 0 : 2);
    }
  int status;
  waitpid (pid, &status, 0);
  if (WIFSIGNALED (status))
    printf ("BUG: fork() after dlclose() of version.dll: killed by signal %d, expected success\n", WTERMSIG (status));
  else
    printf ("%s: fork() after dlclose() of version.dll: exit status %d, expected 0\n", status ? "BUG" : "ok", WEXITSTATUS (status));
}
