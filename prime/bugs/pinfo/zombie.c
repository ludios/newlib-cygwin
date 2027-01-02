// Is a zombie in /proc, and does killpg() find it?
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <unistd.h>

static int listed (pid_t pid)
{
  int found = 0;
  DIR *d = opendir ("/proc");
  for (struct dirent *e; (e = readdir (d)); ) if (atoi (e->d_name) == pid) found = 1;
  closedir (d);
  return found;
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1) _exit (0);
  for (int kind = 0; kind < 3; kind++)
    {
      int p[2];
      pipe (p);
      pid_t pid;
      if (kind == 2)
	posix_spawn (&pid, argv[0], NULL, NULL, (char *[]) { argv[0], "x", NULL }, environ);
      else if (!(pid = fork ()))
	{ 
	  setpgid (0, 0);
	  if (kind == 1) execl (argv[0], argv[0], "x", NULL);
	  _exit (0);
	}
      sleep (1);
      char path[64]; struct stat st;
      sprintf (path, "/proc/%d", pid);
      int l = listed (pid), s = stat (path, &st), k = kill (pid, 0), g = kind < 2 ? killpg (pid, 0) : 0;
      printf ("%s zombie after %s: readdir(\"/proc\") %s it; stat() %d, kill() %d, killpg() %d; expected: finds, 0, 0, 0\n", l && !s && !k && !g ? "ok" : "BUG",
	      kind == 0 ? "fork()" : kind == 1 ? "fork() and exec()" : "posix_spawn()", l ? "finds" : "doesn't find", s, k, g);
      waitpid (pid, NULL, 0);
    }
  return 0;
}
