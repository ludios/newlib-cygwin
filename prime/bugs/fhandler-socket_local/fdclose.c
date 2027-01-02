/* A nonblocking client connects and ends before accept().  accept4() overwrites the FD_CLOSE that the handshake has recorded. */
#include "u.h"
int main (int argc, char **argv)
{
  START ();
  int s = socket (AF_UNIX, SOCK_STREAM, 0); unlink ("fc"); bind_to (s, "fc"); listen (s, 50);
  int how[] = { 0, 1, 2 };
  const char *names[] = { "shutdown (SHUT_WR)", "close()", "exit" };
  for (int i = 0; i < 3; i++)
    {
      int bad = 0, failed = 0, good = 0, n = i ? 100 : 5;
      for (int j = 0; j < n && bad < 2; j++)
        {
          int fd = socket (AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
          if (i < 2) { int r = connect_to (fd, "fc"); if (r && errno != EINPROGRESS) perror ("connect"); }
          if (i == 0) shutdown (fd, SHUT_WR); else if (i == 1) close (fd); else { pid_t p = fork (); if (!p) { connect_to (fd, "fc"); _exit (0); } waitpid (p, 0, 0); close (fd); }
          usleep (20000);
          int c = accept (s, 0, 0);
          if (c < 0) { failed++; if (i == 0) perror ("accept"); }
          else { char b; int r = poll (&(struct pollfd) { c, POLLIN }, 1, 1000); if (r == 1 && read (c, &b, 1) == 0) good++; else bad++; close (c); }
          if (i != 1 && i != 2) close (fd);
        }
      printf ("%s: client does connect(), %s: server sees EOF %d times, never %d times, accept() fails %d times\n", bad ? "BUG" : "ok", names[i], good, bad, failed);
    }
  unlink ("fc");
}
