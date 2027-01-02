/* One large write() of lines to the master, with echo, even with O_NONBLOCK */
#include "pt.h"
int main (void)
{
  start ();
  pid_t r = fork ();
  if (r == 0) { char b[4096]; while (read (s, b, sizeof b) > 0); _exit (0); }
  pid_t w = fork ();
  if (w == 0)
    {
      enum { SIZE = 200000 };
      char *t = malloc (SIZE);
      for (int i = 0; i < SIZE; i++) t[i] = i % 50 == 49 ? '\n' : 'a';
      fcntl (m, F_SETFL, O_RDWR | O_NONBLOCK);
      write (m, t, SIZE);
      _exit (0);
    }
  int st = wait_ms (w, 5000); usleep (500000);
  bool killed = waitpid (w, NULL, WNOHANG) == w;
  result (st == -1, "write() of 200000 bytes with O_NONBLOCK %s (expected: returns)%s", st == -1 ? "hangs" : "returns", st == -1 && !killed ? ", and SIGKILL doesn't end it" : "");
  kill (r, SIGKILL);
  _exit (0);
}
