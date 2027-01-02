/* Output for another console, whose first process has ended, goes to our own
   console, and other programs in that console can't write any more */
#include "con.h"
static void
other (const char *name)	/* in the other console */
{
  if (fork ())
    _exit (0);		/* This process was the owner of the console. */
  signal (SIGHUP, SIG_IGN);
  while (getppid () != 1)
    usleep (1000);
  usleep (300000);
  symlink (ttyname (0), name);
  for (int i = 0, n = 1; i < 40; i++)
    {
      usleep (100000);
      errno = 0;
      if (n == 1 && (n = write (1, "p", 1)) != 1)
	report ("BUG: a program in the other console: write () = %d, %s "
		"(expected: 1)\n", n, strerror (errno));
    }
}
static void
test (void)
{
  char command[500], name[50], tty[50] = {};
  if (main_argc > 1)
    {
      other (main_argv[1]);
      return;
    }
  signal (SIGINT, SIG_IGN);
  sprintf (name, "tty-%d", getpid ());
  /* cmd.exe keeps the other console open. */
  sprintf (command, "cmd.exe /c owner.exe %s & ping -n 8 127.0.0.1 >nul", name);
  STARTUPINFOA si = { .cb = sizeof si, .dwFlags = STARTF_USESHOWWINDOW,
		      .wShowWindow = SW_HIDE };
  PROCESS_INFORMATION pi;
  CreateProcessA (NULL, command, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL,
		  NULL, &si, &pi);
  while (readlink (name, tty, 49) < 0)
    usleep (10000);
  unlink (name);
  out ("\033[H\033[J");
  int fd = open (tty, O_RDWR | O_NOCTTY);
  int n = write (fd, "HELLO", 5);
  report ("%s: write (fd of %s, \"HELLO\") = %d, and our console, %s, shows '%s' "
	  "(expected: '')\n", line (0)[0] ? "BUG" : "ok", tty, n, ttyname (0),
	  line (0));
  usleep (1000000);
}
