/* A directory of /proc on which posix_getdents() was used must still work after
   execve(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/wait.h>

static char buf[65536];

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      int fd = atoi (argv[1]);
      errno = 0;
      ssize_t n = posix_getdents (fd, buf, sizeof buf, 0);
      printf ("%s: %s: posix_getdents() after execve() returned %zd (%s), expected > 0\n", n > 0 ? "ok" : "BUG", argv[2], n, strerror (errno));
      return 42;
    }
  static const char *const dirs[] = { "/tmp", "/proc", "/proc", NULL };
  for (int i = 0; dirs[i]; i++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  if (i == 2)
	    for (int k = 0; k < 20; k++)
	      malloc (100000);
	  int fd = open (dirs[i], O_RDONLY);
	  posix_getdents (fd, buf, 600, 0);
	  fcntl (fd, F_SETFD, 0);
	  char a[12];
	  sprintf (a, "%d", fd);
	  execl (argv[0], argv[0], a, dirs[i], NULL);
	  _exit (1);
	}
      int st;
      waitpid (pid, &st, 0);
      if (st != 42 << 8)
	printf ("BUG: %s: the program crashed in posix_getdents() after execve(), status %#x\n", dirs[i], st);
    }
  return 0;
}
