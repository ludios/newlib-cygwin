/* Several processes wait for clients with poll() and accept(), like a preforking server.  The accepted socket gets
   FD_ACCEPT from the listener, so poll() always says that there is something to read. */
#include "u.h"
int main (void)
{
  START ();
  enum { SERVERS = 4, CLIENTS = 400 };
  int s = socket (AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0); unlink ("pi"); bind_to (s, "pi"); listen (s, 200);
  int p[2]; pipe (p);
  pid_t pids[SERVERS];
  for (int i = 0; i < SERVERS; i++)
    if (!(pids[i] = fork ()))
      for (;;)
        {
          poll (&(struct pollfd) { s, POLLIN }, 1, -1);
          int c = accept4 (s, 0, 0, SOCK_NONBLOCK); if (c < 0) continue;
          /* The client sends nothing. */
          char b; int r = poll (&(struct pollfd) { c, POLLIN }, 1, 0), r2 = read (c, &b, 1);
          b = r == 1 && r2 == -1 && errno == EAGAIN ? 'B' : r == 0 ? 'o' : '?';
          write (p[1], &b, 1); write (c, "x", 1); close (c);
        }
  for (int i = 0; i < 4; i++)
    if (!fork ())
      {
        for (int j = 0; j < CLIENTS / 4; j++) { int fd = socket (AF_UNIX, SOCK_STREAM, 0); char b; if (connect_to (fd, "pi") == 0) read (fd, &b, 1); else perror ("connect"); close (fd); }
        _exit (0);
      }
  int bad = 0, other = 0; char b;
  for (int i = 0; i < CLIENTS && poll (&(struct pollfd) { p[0], POLLIN }, 1, 10000) == 1; i++) { read (p[0], &b, 1); bad += b == 'B'; other += b == '?'; }
  printf ("%s: for %d of %d accepted sockets, poll() says POLLIN although read() fails with EAGAIN (%d other)\n", bad ? "BUG" : "ok", bad, CLIENTS, other);
  for (int i = 0; i < SERVERS; i++) kill (pids[i], SIGKILL);
  unlink ("pi");
}
