/* One process opens the master, another one, which has inherited it, opens the slave after the first one is gone */
#include "pt.h"
int main (int argc, char **argv)
{
  int p[2], r[2], e[2];
  char b[10];
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)			/* 2nd program: after exec */
    {
      m = atoi (argv[1]);
      s = open (ptsname (m), O_RDWR | O_NOCTTY);
      _exit (s < 0 ? errno : 0);
    }
  pipe (p);
  if (fork () == 0)
    {
      m = posix_openpt (O_RDWR | O_NOCTTY); grantpt (m); unlockpt (m);
      if (fork ())
	_exit (0);
      usleep (1000000);
      s = open (ptsname (m), O_RDWR | O_NOCTTY);
      e[0] = s < 0 ? errno : 0;
      write (p[1], e, sizeof e);
      _exit (0);
    }
  read (p[0], e, sizeof e);
  pid_t c = fork ();
  if (c == 0)
    {
      m = posix_openpt (O_RDWR | O_NOCTTY); grantpt (m); unlockpt (m);
      sprintf (b, "%d", m);
      execl (argv[0], argv[0], b, NULL);
      _exit (1);
    }
  int st; waitpid (c, &st, 0); e[1] = WEXITSTATUS (st);
  result (e[0] || e[1], "open() of the slave after the opener of the master has ended: %s; after it has called exec(): %s (expected: no error)",
	  e[0] ? strerror (e[0]) : "no error", e[1] ? strerror (e[1]) : "no error");
}
