/* rename ("prog", "exe"), where "exe" is the end of a longer string, underflows a length. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  system ("rm -rf renexe.d; mkdir renexe.d");
  if (chdir ("renexe.d")) return 1;
#ifdef __CYGWIN__
  system ("cp /bin/true.exe prog.exe");
#else
  system ("touch prog");
#endif
  char name[] = "prog.exe";
  const char *suffix = strchr (name, '.') + 1;	/* "exe" */
  pid_t pid = fork ();
  if (!pid)
    _exit (rename ("prog", suffix) ? 1 : 0);
  int s; waitpid (pid, &s, 0);
  if (s) printf ("BUG: rename (\"prog\", \"exe\"): the process ended with status 0x%x, expected success\n", s);
  else puts ("ok: rename (\"prog\", \"exe\") succeeded");
  return 0;
}
