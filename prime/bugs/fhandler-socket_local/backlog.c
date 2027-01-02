/* More clients connect at once than the backlog allows.  On Linux, connect() waits. */
#include "u.h"
int main (int argc, char **argv)
{
  START ();
  int backlog = argc > 1 ? atoi (argv[1]) : 5, n = argc > 2 ? atoi (argv[2]) : 20;
  int s = socket (AF_UNIX, SOCK_STREAM, 0); unlink ("bl"); bind_to (s, "bl"); listen (s, backlog);
  for (int i = 0; i < n; i++)
    if (!fork ()) { double t = now (); int fd = socket (AF_UNIX, SOCK_STREAM, 0); int r = connect_to (fd, "bl"), e = errno; if (r) printf ("client %d: %s after %.0f ms\n", i, strerror (e), now () - t); _exit (r ? 1 : 0); }
  sleep (4); /* busy */
  fcntl (s, F_SETFL, O_NONBLOCK);
  int ok = 0, st, done = 0; 
  for (double end = now () + 6000; done < n && now () < end;) { int c = accept (s, 0, 0); if (c >= 0) { fcntl (c, F_SETFL, 0); } while (waitpid (-1, &st, WNOHANG) > 0) { done++; ok += st == 0; } usleep (1000); }
  printf ("%s: listen (%d), %d of %d clients could connect, expected all\n", ok == n ? "ok" : "BUG", backlog, ok, n);
  unlink ("bl");
}
