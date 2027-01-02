/* After the peer has reset the connection, a program that ignores write errors
   must be ended by SIGPIPE */
#include "net.h"
int main (void)
{
  int p[2], status;
  INIT;
  tcp_pair (p);
  pid_t pid = fork ();
  if (!pid)
    {
      close (p[1]);
      for (int i = 0; i < 20; i++, usleep (50000))
	write (p[0], "x", 1);
      printf ("the last of 20 write()s: %s\n", strerror (errno));
      _exit (0);
    }
  close (p[0]);
  usleep (300000);
  close (p[1]);		/* A byte is there, unread, so this resets the connection. */
  waitpid (pid, &status, 0);
  printf ("%s: the child %s, expected SIGPIPE\n", WIFSIGNALED (status) && WTERMSIG (status) == SIGPIPE ? "ok" : "BUG",
	  WIFSIGNALED (status) ? strsignal (WTERMSIG (status)) : "wasn't ended by a signal");
}
