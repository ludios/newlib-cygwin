/* cygreadline7.dll needs cygncursesw-10.dll. dlclose() of the former also unloads the
   latter, but not in a child. */
#include <windows.h>
#include "dlltest.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  void *readline = dlopen ("cygreadline7.dll", RTLD_NOW);
  printf ("cygreadline7.dll %p, cygncursesw-10.dll %p\n", readline, GetModuleHandleA ("cygncursesw-10.dll"));
  pid_t pid = fork ();
  if (pid > 0) wait (NULL);
  dlclose (readline);
  printf ("%s: cygncursesw-10.dll %s after dlclose() in the %s, expected unloaded\n", GetModuleHandleA ("cygncursesw-10.dll") ? "BUG" : "ok", GetModuleHandleA ("cygncursesw-10.dll") ? "still loaded" : "unloaded", pid ? "parent" : "child");
}
