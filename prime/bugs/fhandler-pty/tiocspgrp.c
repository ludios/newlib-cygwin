/* ioctl (fd, TIOCSPGRP, &pgid), which takes a pointer on Linux and the BSDs */
#include "pt.h"
int main (void)
{
  int p[2], r[3];
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  if (forkpty (&m, NULL, NULL, NULL) == 0)
    {
      pid_t g = getpgrp ();
      r[0] = ioctl (0, TIOCSPGRP, &g); r[1] = errno; r[2] = tcgetpgrp (0) == g;
      write (p[1], r, sizeof r);
      _exit (0);
    }
  read (p[0], r, sizeof r);
  result (r[0] || !r[2], "ioctl (0, TIOCSPGRP, &pgid): %d, %s, foreground group %s (expected: 0, and unchanged)", r[0], r[0] ? strerror (r[1]) : "no error", r[2] ? "unchanged" : "changed");
}
