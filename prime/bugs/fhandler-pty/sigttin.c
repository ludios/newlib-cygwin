/* A process in the background that ignores SIGTTIN must not get the input.  The cause is in fhandler/termios.cc, bg_check(). */
#include "pt.h"
int main (void)
{
  int p[2], r[2];
  char b[10];
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  if (forkpty (&m, NULL, NULL, NULL) == 0)
    {
      signal (SIGTTIN, SIG_IGN);
      pid_t c = fork ();
      if (c == 0) { setpgid (0, 0); usleep (200000); r[0] = timed_read (0, b, sizeof b, 3000); r[1] = errno; write (p[1], r, sizeof r); _exit (0); }
      sleep (5);
      _exit (0);
    }
  sleep (1); write (m, "line\n", 5);
  read (p[0], r, sizeof r);
  result (r[0] != -1 || r[1] != EIO, "read() in the background with SIGTTIN ignored: %d, %s (expected: -1, %s)", r[0], r[0] < 0 ? strerror (r[1]) : "no error", strerror (EIO));
}
