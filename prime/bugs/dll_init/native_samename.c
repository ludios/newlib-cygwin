/* dlopen() of a second Windows DLL with the same file name as the first, but in
   another directory, ends the process at once, with exit status 0. */
#include "dlltest.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("a", 0755); mkdir ("b", 0755);
  copy ("/cygdrive/c/Windows/System32/version.dll", "a/same.dll");
  copy ("/cygdrive/c/Windows/System32/version.dll", "b/same.dll");
  pid_t pid = fork ();
  if (pid == 0)
    {
      void *a = dlopen ("./a/same.dll", RTLD_NOW);
      void *b = dlopen ("./b/same.dll", RTLD_NOW);
      _exit (a && b ? 42 : 1);
    }
  int status;
  waitpid (pid, &status, 0);
  printf ("%s: dlopen() of a/same.dll and b/same.dll: wait status %#x, expected %#x\n", status == 42 << 8 ? "ok" : "BUG", status, 42 << 8);
}
