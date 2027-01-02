/* lseek() on a descriptor of a directory: to 0 must work, as for other directories,
   and must never crash.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const dirs[] = { "/tmp", "/proc", "/proc/self", "/proc/net",
    "/dev/disk", "/proc/registry/HKEY_CURRENT_USER", "/proc/registry/HKEY_LOCAL_MACHINE", NULL };
  for (int i = 0; dirs[i]; i++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  int fd = open (dirs[i], O_RDONLY | O_DIRECTORY);
	  if (fd < 0)
	    {
	      printf ("%s: not here (%s)\n", dirs[i], strerror (errno));
	      _exit (0);
	    }
	  errno = 0;
	  long long r = lseek (fd, 0, SEEK_SET);
	  printf ("%s: %s: lseek (fd, 0, SEEK_SET) returned %lld, errno %d, expected 0\n", r ? "BUG" : "ok", dirs[i], r, errno);
	  _exit (0);
	}
      int st;
      waitpid (pid, &st, 0);
      if (WIFSIGNALED (st))
	printf ("BUG: %s: lseek (fd, 0, SEEK_SET) crashed with signal %d\n", dirs[i], WTERMSIG (st));
    }
  return 0;
}
