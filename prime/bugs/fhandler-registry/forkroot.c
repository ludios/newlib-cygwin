/* After fork(), the descriptor of a root key, such as HKEY_CURRENT_USER, has a
   handle in the child that is not its own.  So using it there fails, and
   close() can close another file.  Only uses POSIX functions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
int main (int argc, char **argv)
{
  const char *name = argc > 1 ? argv[1] : "/proc/registry/HKEY_CURRENT_USER";
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGPIPE, SIG_IGN);
  int count[4] = { 0 };
  for (int k = 0; k < 30; k++)
    {
      /* Other open files make the handle a different one each time. */
      int x[30]; for (int i = 0; i < k; i++) x[i] = open ("/dev/null", O_RDONLY);
      int fd = open (name, O_RDONLY);
      for (int i = 0; i < k; i++) close (x[i]);
      if (fd < 0) { perror (name); return 2; }
      pid_t pid = fork ();
      if (!pid)
	{
	  alarm (20);
	  int p[60][2], result = 0, nfd = dup (fd);
	  if (nfd < 0) result |= 1; else close (nfd);
	  for (int i = 0; i < 60; i++) if (pipe (p[i])) { perror ("pipe"); _exit (0); }
	  if (close (fd)) result |= 2;
	  for (int i = 0; i < 60; i++)
	    {
	      char c;
	      fcntl (p[i][0], F_SETFL, O_NONBLOCK);
	      if (write (p[i][1], "x", 1) != 1 || read (p[i][0], &c, 1) != 1) result |= 4;
	    }
	  _exit (result);
	}
      int st = -1, t = 0;
      while (waitpid (pid, &st, WNOHANG) == 0 && t++ < 100) usleep (100000);
      close (fd);
      if (t > 100) { count[3]++; kill (pid, SIGKILL); if (getenv ("V")) printf ("k %d hangs\n", k); }
      else if (!WIFEXITED (st)) { count[3]++; if (getenv ("V")) printf ("k %d status %x\n", k, st); }
      else { if (getenv ("V")) printf ("k %d result %x\n", k, st); st = WEXITSTATUS (st); count[0] += st & 1; count[1] += st >> 1 & 1; count[2] += st >> 2 & 1; }
    }
  printf ("%s: %s: in 30 children, dup() failed in %d, close() failed in %d, it closed a pipe instead in %d, and %d crashed or hung; expected 0\n",
	  count[0] || count[1] || count[2] || count[3] ? "BUG" : "ok", name, count[0], count[1], count[2], count[3]);
  return 0;
}
