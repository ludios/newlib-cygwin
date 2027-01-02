/* setservent (1) and setprotoent (1) leave a descriptor open in the programs
   that the process starts.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/wait.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      int n = 0;
      for (int fd = 3; fd < 20; fd++)
	{
	  char l[30], t[300];
	  if (fcntl (fd, F_GETFD) < 0)
	    continue;
	  sprintf (l, "/proc/self/fd/%d", fd);
	  ssize_t r = readlink (l, t, sizeof t - 1);
	  t[r < 0 ? 0 : r] = 0;
	  printf ("  descriptor %d in the new program: %s\n", fd, t);
	  n++;
	}
      return n;
    }
  for (int fd = 3; fd < 20; fd++)
    close (fd);
  setservent (1);
  setprotoent (1);
  getservent ();
  getprotoent ();
  pid_t pid = fork ();
  if (!pid)
    {
      execl ("/proc/self/exe", argv[0], "child", NULL);
      _exit (99);
    }
  int st;
  waitpid (pid, &st, 0);
  printf ("%s %d descriptors inherited through exec, expected: 0\n", WEXITSTATUS (st) ? "BUG" : "ok", WEXITSTATUS (st));
}
