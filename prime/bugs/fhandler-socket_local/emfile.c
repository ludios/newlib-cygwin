/* accept() that fails with EMFILE closes the client's connection.  On Linux, the client stays in the queue. */
#include "u.h"
int main (void)
{
  START (); int s = socket (AF_UNIX, SOCK_STREAM, 0), last = -1, fd, st; unlink ("em"); bind_to (s, "em"); listen (s, 5);
  pid_t pid = fork ();
  if (!pid) { char c; int f = socket (AF_UNIX, SOCK_STREAM, 0); alarm (10); int r = connect_to (f, "em"); _exit (r == 0 && read (f, &c, 1) == 1 ? 0 : 1); }
  while ((fd = dup (s)) >= 0) last = fd;
  poll (&(struct pollfd) { s, POLLIN }, 1, 5000);
  int r = accept (s, 0, 0), e = errno; close (last); close (last - 1);
  fcntl (s, F_SETFL, O_NONBLOCK); poll (&(struct pollfd) { s, POLLIN }, 1, 1000);
  int c = accept (s, 0, 0); if (c >= 0) write (c, "x", 1);
  waitpid (pid, &st, 0);
  printf ("%s: accept(): %d (%s); after closing some files, accept() %s the client, which was %s\n", st ? "BUG" : "ok", r, strerror (e), c >= 0 ? "returns" : "doesn't return", st ? "disconnected" : "served"); unlink ("em");
}
