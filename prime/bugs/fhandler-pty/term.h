/* A terminal with a pseudo console: it answers the questions where its cursor is */
#include "pt.h"
static char out[1 << 21];
static size_t got, answered;

static void
talk_ms (int ms, const char *until)
{
  for (double end = now () + ms; now () < end && !(until && strstr (out, until)); )
    {
      struct pollfd p = { m, POLLIN };
      if (poll (&p, 1, 20) != 1)
	continue;
      int n = read (m, out + got, 4096);
      if (n <= 0)
	break;
      got += n;
      out[got] = 0;
      for (char *q; (q = strstr (out + answered, "\033[")) && strlen (q) >= 4; answered = q + 2 - out)
	if (!strncmp (q, "\033[6n", 4))
	  write (m, "\033[1;1R", 6);
	else if (!strncmp (q, "\033[c", 3))
	  write (m, "\033[?1;2c", 7);
    }
}

static void
show (const char *what)
{
  printf ("%s: [", what);
  for (char *q = out; *q; q++)
    *q < ' ' ? printf ("\\%o", (unsigned char) *q) : putchar (*q);
  printf ("]\n");
}

/* Start a program in a new terminal.  pcon: whether it has a pseudo console */
static pid_t
start_term (bool pcon, void (*program) (void))
{
  setvbuf (stdout, NULL, _IONBF, 0);
  got = answered = out[0] = 0;
  pid_t pid = forkpty (&m, NULL, NULL, NULL);
  if (pid == 0)
    {
      setenv ("TERM", "xterm", 1);
      setenv ("PATH", "/bin:/cygdrive/c/Windows/System32", 1);
      setenv ("CYGWIN", pcon ? "nodisable_pcon" : "disable_pcon", 1);
      program ();
      _exit (0);
    }
  return pid;
}

static pid_t
cmd (const char *command)
{
  pid_t pid = fork ();
  if (pid == 0)
    {
      execl (getenv ("COMSPEC"), "cmd.exe", "/v:on", "/c", command, NULL);
      _exit (1);
    }
  return pid;
}
