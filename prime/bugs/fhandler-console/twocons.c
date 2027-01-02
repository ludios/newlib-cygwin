/* A process that reads from two consoles gets the input of the one from the
   other */
#include "con.h"
static void
test (void)
{
  char name[50], tty[50] = {}, b[100] = {};
  int n, fd;
  signal (SIGINT, SIG_IGN);
  if (main_argc > 1)	/* in the other console */
    {
      symlink (ttyname (0), main_argv[1]);
      usleep (1000000);
      type ("other\r");
      sleep (4);
      return;
    }
  sprintf (name, "tty-%d", getpid ());
  if (!fork ())
    {
      start_in_console (name, 10);
      _exit (0);
    }
  while ((n = readlink (name, tty, 49)) < 0)
    usleep (10000);
  unlink (name);
  fd = open (tty, O_RDWR | O_NOCTTY);
  struct pollfd p = { fd, POLLIN }, q = { 0, POLLIN };
  n = poll (&p, 1, 3000);
  if (n == 1 && poll (&q, 1, 0) > 0)
    n = read (0, b, 100);
  else
    n = 0;
  report ("%s: 'other' was typed in %s, and read () from %s gives %d bytes: "
	  "'%.5s' (expected: nothing)\n", n ? "BUG" : "ok", tty, ttyname (0), n,
	  b);
}
