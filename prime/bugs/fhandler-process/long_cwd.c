/* readlink ("/proc/self/cwd") in a directory whose path is longer than
   PATH_MAX must fail with ENAMETOOLONG, and not crash. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

static char name[201], buf[40000];

int
main ()
{
  int i, n, status;
  setvbuf (stdout, NULL, _IONBF, 0);
  memset (name, 'd', 200);
  mkdir ("/tmp", 01777);
  chdir ("/tmp");
  for (n = 0; n < 30; n++)
    {
      if (mkdir (name, 0700) && errno != EEXIST)
	{
	  printf ("mkdir %d: %s\n", n, strerror (errno));
	  break;
	}
      if (chdir (name))
	{
	  printf ("chdir %d: %s\n", n, strerror (errno));
	  break;
	}
    }
  char *cwd = getcwd (buf, sizeof buf);
  printf ("the path of the directory has %d characters\n", cwd ? (int) strlen (cwd) : -1);
  pid_t pid = fork ();
  if (!pid)
    {
      errno = 0;
      ssize_t r = readlink ("/proc/self/cwd", buf, sizeof buf);
      printf ("readlink = %zd, %s\n", r, strerror (errno));
      _exit (0);
    }
  for (i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("BUG: readlink() hangs, expected ENAMETOOLONG\n");
      kill (pid, SIGKILL);
      _exit (0);	/* leaves the directories */
    }
  else if (WIFSIGNALED (status))
    printf ("BUG: readlink() crashed: %s, expected ENAMETOOLONG\n", strsignal (WTERMSIG (status)));
  else
    printf ("ok: the child ended with status %#x\n", status);
  for (i = 0; i < n; i++)
    if (chdir ("..") || rmdir (name))
      {
	printf ("rmdir %d: %s\n", i, strerror (errno));
	break;
      }
}
