/* dlopen() of a second Windows DLL with the same name in another directory ends
   the process, with exit status 0 or a message about fork(). */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  system ("mkdir -p a b; cp /cygdrive/c/Windows/System32/version.dll a/plugin.dll; cp a/plugin.dll b/plugin.dll");
  pid_t pid = fork ();
  if (pid == 0)
    {
      void *h1 = dlopen ("a/plugin.dll", RTLD_LAZY), *h2 = dlopen ("b/plugin.dll", RTLD_LAZY);
      _exit (h1 && h2 && h1 != h2 ? 42 : 2);
    }
  int status;
  waitpid (pid, &status, 0);
  printf ("%s: dlopen() of a/plugin.dll and b/plugin.dll: wait status %#x, expected 0x2a00\n", status == 0x2a00 ? "ok" : "BUG", status);
}
