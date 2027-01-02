/* detach0.dll's DllMain() returns FALSE for DLL_PROCESS_DETACH, which Windows
   ignores. But Cygwin then doesn't run the destructors, and keeps the unloaded
   DLL in its list, so that the next fork() crashes. */
#include "dlltest.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      void *dll = dlopen ("./detach0.dll", RTLD_NOW);
      if (!dll || dlclose (dll)) _exit (1);
      pid_t child = fork ();
      if (child == 0) _exit (0);
      _exit (child > 0 ? 0 : 2);
    }
  int status;
  waitpid (pid, &status, 0);
  printf ("%s: fork() after dlclose() of detach0.dll: wait status %#x, expected 0\n", status ? "BUG" : "ok", status);
}
