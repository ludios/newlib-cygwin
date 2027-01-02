/* Datagrams get lost if the receiver is slower than the sender.  On Linux, the sender waits. */
#include "u.h"
int main (void)
{
  START ();
  enum { N = 2000, SIZE = 1000 }; int p[2], got = 0, sent = 0; char b[SIZE];
  socketpair (AF_UNIX, SOCK_DGRAM, 0, p); int q[2]; pipe (q);
  pid_t pid = fork ();
  if (!pid) { for (int i = 0; i < N; i++) { memset (b, 1, sizeof b); sent += write (p[0], b, sizeof b) == sizeof b; } write (q[1], &sent, sizeof sent); _exit (0); }
  while (poll (&(struct pollfd) { p[1], POLLIN }, 1, 2000) == 1 && read (p[1], b, sizeof b) == SIZE) { got++; for (double end = now () + 0.1; now () < end;); /* 0.1 ms of work */ }
  read (q[0], &sent, sizeof sent);
  printf ("%s: %d write() calls succeeded, but only %d datagrams arrived\n", got == sent ? "ok" : "BUG", sent, got);
}
