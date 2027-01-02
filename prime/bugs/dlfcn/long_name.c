/* dlopen() of a very long name ends the process. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char name[70001];
  memset (name, 'a', sizeof name - 1);
  pid_t pid = fork ();
  if (pid == 0) _exit (dlopen (name, RTLD_LAZY) ? 2 : 42);
  int status;
  waitpid (pid, &status, 0);
  printf ("%s: dlopen() of a name of 70000 characters: wait status %#x, expected 0x2a00 (dlopen() returned NULL)\n", status == 0x2a00 ? "ok" : "BUG", status);
}
