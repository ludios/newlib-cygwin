/* The first key after changing the size of the window gets lost sometimes */
#define SECONDS 60
#include "con.h"
static volatile int got;
static void handler (int s) { got++; }
static void
test (void)
{
  char b[100];
  int fds[2], lost = 0, i;
  signal (SIGINT, SIG_IGN);
  set_raw (1, 0);
  pipe (fds);
  pid_t pid = fork ();
  if (!pid)
    {
      struct sigaction a = { .sa_handler = handler };
      sigaction (SIGWINCH, &a, NULL);
      for (;;)
	{
	  int n = read (0, b, 100);
	  if (n > 0)
	    write (fds[1], b, n);
	}
    }
  HANDLE h = screen ();
  double end = now () + 30000;
  fcntl (fds[0], F_SETFL, O_NONBLOCK);
  for (i = 0; now () < end; i++)
    {
      SMALL_RECT r = { 0, 0, i % 2 ? 99 : 79, 24 };
      SetConsoleWindowInfo (h, TRUE, &r);
      usleep (150000);
      type ("x");
      usleep (50000);
      if (read (fds[0], b, 100) <= 0)
	{
	  lost++;
	  type ("y");
	  usleep (100000);
	  (void) !read (fds[0], b, 100);
	}
    }
  kill (pid, SIGKILL);
  report ("%s: read () didn't get %d of %d keys that were pressed after the "
	  "size changed (expected: 0)\n", lost ? "BUG" : "ok", lost, i);
}
