/* stat ("/proc/self/cwd") etc. when the working directory has a path of more than 4095 characters */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <limits.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#ifdef __CYGWIN__
#include <sys/cygwin.h>
#include <windows.h>
static void kill_it (int pid) { TerminateProcess (OpenProcess (PROCESS_TERMINATE, 0, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid)), 1); }
#else
#define kill_it(pid) kill (pid, SIGKILL)
#endif
static int run (const char *name, int which)
{
  int st; struct stat s; char b[2 * PATH_MAX];
  int pid = fork ();
  if (!pid)
    {
      int r = -1, n = PATH_MAX; errno = 0;
      if (which == 0) r = stat ("/proc/self/cwd", &s);
      if (which == 1) r = readlink ("/proc/self/cwd", b, sizeof b);
      if (which == 2)
        {
	  memset (b, 0, sizeof b);
	  r = realpath (".", b) ? 0 : -1;
	  while (n < sizeof b && !b[n]) n++;
	  if (n < sizeof b) { printf ("BUG: realpath () wrote %zu bytes into a buffer of PATH_MAX = %d bytes, expected ENAMETOOLONG\n", strlen (b) + 1, PATH_MAX); _exit (0); }
	}
      printf ("   %s: %d, %s\n", name, r, strerror (errno)); _exit (0);
    }
  int t; for (t = 0; t < 100 && waitpid (-1, &st, WNOHANG) == 0; t++) usleep (100000);
  if (t == 100) { printf ("BUG: %s hangs, expected 0 or ENAMETOOLONG\n", name); kill_it (pid); waitpid (pid, &st, 0); return 0; }
  if (WIFSIGNALED (st)) printf ("BUG: %s kills the process with signal %d, expected 0 or ENAMETOOLONG\n", name, WTERMSIG (st));
  else if (WEXITSTATUS (st)) printf ("BUG: %s ended the process with status 0x%x, expected 0\n", name, WEXITSTATUS (st));
  else printf ("ok: %s\n", name);
}
int main (int argc, char **argv)
{
  char d[251]; int i, n = argc > 1 ? atoi (argv[1]) : 18;
  setvbuf (stdout, NULL, _IONBF, 0); setbuf (stderr, NULL);
  memset (d, 'd', 250); d[250] = 0;
  mkdir ("deep", 0755); chdir ("deep");
  for (i = 0; i < n; i++) { if (mkdir (d, 0755) && errno != EEXIST) perror ("mkdir"); if (chdir (d)) perror ("chdir"); }
  char *c = getcwd (NULL, 0); printf ("   length of getcwd(): %zd\n", c ? strlen (c) : -1);
  run ("stat (\"/proc/self/cwd\")", 0);
  run ("readlink (\"/proc/self/cwd\")", 1);
  run ("realpath (\".\", buffer)", 2);
  return 0;
}
