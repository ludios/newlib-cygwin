/* A socket's file opened with O_PATH: poll() fails with EFAULT, and fork() prints errors. */
#include "u.h"
int main (void)
{
  START (); unlink ("op"); bind_to (socket (AF_UNIX, SOCK_STREAM, 0), "op"); int fd = open ("op", O_PATH | O_CLOEXEC);
  struct pollfd p = { fd, POLLIN }; int r = poll (&p, 1, 100), e = errno;
  printf ("%s: poll() of an O_PATH descriptor of a socket: %d (%s), revents %x, expected 1 and POLLNVAL (%x)\n", r == 1 && p.revents == POLLNVAL ? "ok" : "BUG", r, err (r < 0 ? e : 0), p.revents, POLLNVAL);
  int q[2], saved = dup (2); pipe (q); dup2 (q[1], 2); pid_t pid = fork (); if (!pid) _exit (0); waitpid (pid, 0, 0); dup2 (saved, 2); close (q[1]);
  char b[500] = ""; read (q[0], b, 499); printf ("%s: fork() has printed \"%s\", expected nothing\n", *b ? "BUG" : "ok", b); unlink ("op");
}
