/* A server answers and closes the connection without having read everything.  On Linux, the client still gets the answer. */
#include "u.h"
int main (void)
{
  START ();
  enum { N = 50 };
  int got = 0, e = 0;
  for (int i = 0; i < N; i++)
    {
      int p[2]; char buf[20000] = "request", answer[10];
      socketpair (AF_UNIX, SOCK_STREAM, 0, p);
      pid_t pid = fork ();
      if (!pid) { close (p[0]); read (p[1], buf, 100); write (p[1], "error", 5); _exit (0); }
      close (p[1]);
      signal (SIGPIPE, SIG_IGN);
      write (p[0], buf, sizeof buf);
      waitpid (pid, 0, 0);
      int r = read (p[0], answer, sizeof answer);
      if (r == 5) got++; else e = errno;
      close (p[0]);
    }
  printf ("%s: the client has got the answer %d of %d times, otherwise read() failed with \"%s\", expected always\n", got == N ? "ok" : "BUG", got, N, err (e));
}
